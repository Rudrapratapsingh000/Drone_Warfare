#!/usr/bin/env python3
"""
Procedural PBR Texture Generator for DRONE WARFARE — Battle for the Core.
Generates 1024x1024 (and 2048x2048 floor) Albedo, Normal, Metallic, Roughness,
AO, and Emissive texture sets matching docs/references/ref_08_neon_foundry_materials.jpg.
"""

import os
import math
import numpy as np
from PIL import Image, ImageDraw, ImageFilter

OUT_DIR = os.path.join("assets", "textures", "pbr")


def fbm_noise(size: int, octaves: int = 5, seed: int = 42) -> np.ndarray:
    rng = np.random.default_rng(seed)
    acc = np.zeros((size, size), dtype=np.float32)
    amp = 0.5
    norm = 0.0
    for o in range(octaves):
        grid = max(4, min(size, 4 * (2 ** o)))
        coarse = rng.random((grid, grid), dtype=np.float32)
        img = Image.fromarray((coarse * 255.0).astype(np.uint8)).resize(
            (size, size), resample=Image.Resampling.BILINEAR
        )
        acc += (np.asarray(img, dtype=np.float32) / 255.0) * amp
        norm += amp
        amp *= 0.5
    return acc / max(norm, 1e-6)


def brushed_noise(size: int, seed: int = 10) -> np.ndarray:
    rng = np.random.default_rng(seed)
    streaks = rng.random((size, max(8, size // 16)), dtype=np.float32)
    img = Image.fromarray((streaks * 255.0).astype(np.uint8)).resize(
        (size, size), resample=Image.Resampling.BILINEAR
    )
    arr = np.asarray(img, dtype=np.float32) / 255.0
    fine = fbm_noise(size, octaves=4, seed=seed + 101)
    return np.clip(arr * 0.65 + fine * 0.35, 0.0, 1.0)


def height_to_normal(height: np.ndarray, strength: float = 3.0) -> np.ndarray:
    h = height.astype(np.float32)
    dx = (np.roll(h, -1, axis=1) - np.roll(h, 1, axis=1)) * 0.5 * strength
    dy = (np.roll(h, -1, axis=0) - np.roll(h, 1, axis=0)) * 0.5 * strength
    nx = -dx
    ny = -dy
    nz = np.ones_like(h)
    length = np.sqrt(nx * nx + ny * ny + nz * nz) + 1e-6
    nx /= length
    ny /= length
    nz /= length
    rgb = np.stack([(nx * 0.5 + 0.5), (ny * 0.5 + 0.5), (nz * 0.5 + 0.5)], axis=-1)
    return np.clip(rgb * 255.0, 0, 255).astype(np.uint8)


def save_map(mat_dir: str, name: str, arr: np.ndarray):
    os.makedirs(mat_dir, exist_ok=True)
    if arr.dtype != np.uint8:
        arr = np.clip(arr * 255.0, 0, 255).astype(np.uint8)
    Image.fromarray(arr).save(os.path.join(mat_dir, f"{name}.png"))


def save_pbr_set(mat_name: str, albedo: np.ndarray, height: np.ndarray,
                 metallic: np.ndarray, roughness: np.ndarray, ao: np.ndarray,
                 emissive: np.ndarray | None = None, normal_strength: float = 3.2):
    d = os.path.join(OUT_DIR, mat_name)
    normal = height_to_normal(height, strength=normal_strength)
    save_map(d, "albedo", albedo)
    save_map(d, "normal", normal)
    save_map(d, "metallic", np.clip(metallic, 0.0, 1.0))
    save_map(d, "roughness", np.clip(roughness, 0.04, 1.0))
    save_map(d, "ao", np.clip(ao, 0.0, 1.0))
    if emissive is None:
        emissive = np.zeros_like(albedo)
    save_map(d, "emissive", emissive)
    print(f"  [Texture] {mat_name} ({albedo.shape[1]}x{albedo.shape[0]})")


def draw_panel_seams_and_bolts(size: int, divisions: int = 4, bolt_step: int = 128):
    seam_img = Image.new("L", (size, size), 255)
    bolt_img = Image.new("L", (size, size), 0)
    sd = ImageDraw.Draw(seam_img)
    bd = ImageDraw.Draw(bolt_img)
    step = size // divisions
    for i in range(divisions):
        p = i * step
        sd.rectangle([p, 0, p + 4, size], fill=45)
        sd.rectangle([0, p, size, p + 4], fill=45)
        # Diagonal industrial armor cut in alternate panels
        if i % 2 == 0:
            sd.line([(p + 20, p + 20), (p + step - 20, p + step - 20)], fill=90, width=3)
    # Bolts along seam edges
    for y in range(24, size, step):
        for x in range(24, size, bolt_step):
            bd.ellipse([x - 5, y - 5, x + 5, y + 5], fill=240)
            bd.ellipse([x - 2, y - 2, x + 2, y + 2], fill=130)
            bd.ellipse([x - 5, y + step - 48 - 5, x + 5, y + step - 48 + 5], fill=240)
    seam_blur = seam_img.filter(ImageFilter.GaussianBlur(radius=1.5))
    seam = np.asarray(seam_blur, dtype=np.float32) / 255.0
    bolts = np.asarray(bolt_img, dtype=np.float32) / 255.0
    return seam, bolts


def build_titanium_armor(size: int = 1024):
    brush = brushed_noise(size, seed=11)
    wear = fbm_noise(size, octaves=5, seed=22)
    seam, bolts = draw_panel_seams_and_bolts(size, divisions=4, bolt_step=128)
    scratches = np.where(fbm_noise(size, octaves=6, seed=33) > 0.72, 1.0, 0.0).astype(np.float32)

    base_gray = 0.42 + brush * 0.16 + wear * 0.08 + scratches * 0.14
    base_gray *= (0.45 + 0.55 * seam)
    albedo = np.stack([base_gray * 0.88, base_gray * 0.94, base_gray * 1.03], axis=-1)
    albedo = np.clip(albedo + bolts[..., None] * 0.12, 0.0, 1.0)

    height = seam * 0.72 + bolts * 0.25 + brush * 0.10 - scratches * 0.08
    metallic = np.full((size, size), 0.88, dtype=np.float32) - (1.0 - seam) * 0.25
    roughness = np.clip(0.28 + (1.0 - brush) * 0.18 + (1.0 - seam) * 0.30 - scratches * 0.10, 0.12, 0.92)
    ao = np.clip(0.35 + 0.65 * seam - bolts * 0.10, 0.20, 1.0)
    save_pbr_set("titanium_armor", albedo, height, metallic, roughness, ao, normal_strength=4.2)


def build_dark_gunmetal(size: int = 1024):
    grain = fbm_noise(size, octaves=5, seed=44)
    seam, bolts = draw_panel_seams_and_bolts(size, divisions=4, bolt_step=96)
    # Recessed louver rib pattern
    yy, xx = np.mgrid[0:size, 0:size]
    louver = (np.sin(yy * (2.0 * math.pi / 32.0)) * 0.5 + 0.5)
    louver_mask = ((xx % 256 > 40) & (xx % 256 < 216) & (yy % 256 > 128) & (yy % 256 < 224)).astype(np.float32)

    val = (0.14 + grain * 0.07) * (0.55 + 0.45 * seam)
    val = val * (1.0 - louver_mask * 0.45 * (1.0 - louver))
    albedo = np.stack([val * 0.88, val * 0.96, val * 1.10], axis=-1)
    height = seam * 0.65 + bolts * 0.22 - louver_mask * (1.0 - louver) * 0.35 + grain * 0.08
    metallic = np.full((size, size), 0.82, dtype=np.float32)
    roughness = np.clip(0.36 + grain * 0.20 + louver_mask * 0.15, 0.18, 0.90)
    ao = np.clip(0.35 + 0.65 * seam - louver_mask * (1.0 - louver) * 0.35, 0.18, 1.0)
    save_pbr_set("dark_gunmetal", albedo, height, metallic, roughness, ao, normal_strength=4.0)


def build_painted_steel(size: int = 1024):
    noise = fbm_noise(size, octaves=5, seed=55)
    brush = brushed_noise(size, seed=56)
    seam, bolts = draw_panel_seams_and_bolts(size, divisions=2, bolt_step=128)
    edge_chip = np.clip((1.0 - seam) * 1.4 * noise, 0.0, 1.0)

    # Metallic Steel #263548 base + subtle exposed metal on worn edges
    paint = np.array([0.149, 0.208, 0.282], dtype=np.float32)
    bare = np.array([0.42, 0.48, 0.55], dtype=np.float32)
    albedo = paint[None, None, :] * (0.82 + 0.35 * noise[..., None])
    albedo = albedo * (1.0 - edge_chip[..., None]) + bare[None, None, :] * edge_chip[..., None]
    albedo *= (0.55 + 0.45 * seam[..., None])

    height = seam * 0.70 + bolts * 0.20 + brush * 0.08
    metallic = np.clip(0.42 + edge_chip * 0.45, 0.0, 1.0)
    roughness = np.clip(0.46 + noise * 0.18 - edge_chip * 0.20, 0.18, 0.92)
    ao = np.clip(0.40 + 0.60 * seam, 0.20, 1.0)
    save_pbr_set("painted_steel", albedo, height, metallic, roughness, ao, normal_strength=3.6)


def build_carbon_fiber(size: int = 1024):
    yy, xx = np.mgrid[0:size, 0:size]
    cell = 16
    u = (xx // cell) % 4
    v = (yy // cell) % 4
    twill = (((u + v) % 4) < 2).astype(np.float32)
    sub_u = (xx % cell) / float(cell)
    sub_v = (yy % cell) / float(cell)
    strand = np.where(twill > 0.5, np.sin(sub_u * math.pi), np.sin(sub_v * math.pi)).astype(np.float32)

    albedo = np.stack([0.07 + strand * 0.06, 0.08 + strand * 0.07, 0.10 + strand * 0.08], axis=-1)
    height = 0.5 + strand * 0.45
    metallic = np.full((size, size), 0.20, dtype=np.float32)
    roughness = np.clip(0.24 + (1.0 - strand) * 0.22, 0.15, 0.65)
    ao = np.clip(0.65 + strand * 0.35, 0.4, 1.0)
    save_pbr_set("carbon_fiber", albedo, height, metallic, roughness, ao, normal_strength=4.5)


def build_industrial_concrete(size: int = 1024):
    coarse = fbm_noise(size, octaves=6, seed=77)
    fine = fbm_noise(size, octaves=3, seed=78)
    seam, _ = draw_panel_seams_and_bolts(size, divisions=2, bolt_step=512)
    pits = np.where(fine < 0.28, -0.20, 0.0).astype(np.float32)

    g = np.clip((0.28 + coarse * 0.18 + pits * 0.35) * (0.55 + 0.45 * seam), 0.08, 0.55)
    albedo = np.stack([g * 0.96, g * 0.99, g * 1.05], axis=-1)
    height = seam * 0.60 + coarse * 0.28 + pits * 0.35
    metallic = np.zeros((size, size), dtype=np.float32)
    roughness = np.clip(0.78 + coarse * 0.18, 0.65, 0.98)
    ao = np.clip(0.45 + 0.55 * seam + pits * 0.25, 0.25, 1.0)
    save_pbr_set("industrial_concrete", albedo, height, metallic, roughness, ao, normal_strength=4.0)


def build_hazard_stripes(size: int = 1024):
    yy, xx = np.mgrid[0:size, 0:size]
    wear = fbm_noise(size, octaves=5, seed=88)
    scratches = fbm_noise(size, octaves=6, seed=89)
    stripe = (((xx + yy) // 96) % 2 == 0).astype(np.float32)

    amber = np.array([0.990, 0.540, 0.060], dtype=np.float32)
    black = np.array([0.075, 0.085, 0.105], dtype=np.float32)
    bare = np.array([0.36, 0.42, 0.48], dtype=np.float32)

    chip = np.clip((scratches - 0.64) * 4.5, 0.0, 1.0)
    albedo = amber[None, None, :] * stripe[..., None] + black[None, None, :] * (1.0 - stripe[..., None])
    albedo *= (0.78 + 0.30 * wear[..., None])
    albedo = albedo * (1.0 - chip[..., None]) + bare[None, None, :] * chip[..., None]

    height = 0.70 - chip * 0.35 + wear * 0.15
    metallic = np.clip(0.25 + chip * 0.55, 0.0, 1.0)
    roughness = np.clip(0.42 + wear * 0.24 - chip * 0.18, 0.20, 0.88)
    ao = np.clip(0.80 + wear * 0.20 - chip * 0.15, 0.4, 1.0)
    save_pbr_set("hazard_stripes", albedo, height, metallic, roughness, ao, normal_strength=3.0)


def build_warning_orange(size: int = 1024):
    wear = fbm_noise(size, octaves=5, seed=91)
    seam, bolts = draw_panel_seams_and_bolts(size, divisions=4, bolt_step=128)
    amber = np.array([0.98, 0.45, 0.04], dtype=np.float32)
    bare = np.array([0.32, 0.38, 0.44], dtype=np.float32)
    chip = np.clip((wear - 0.68) * 3.8, 0.0, 1.0)
    albedo = amber[None, None, :] * (0.85 + 0.25 * wear[..., None])
    albedo = albedo * (1.0 - chip[..., None]) + bare[None, None, :] * chip[..., None]
    albedo *= (0.58 + 0.42 * seam[..., None])

    height = seam * 0.70 + bolts * 0.20 - chip * 0.20
    metallic = np.clip(0.30 + chip * 0.55, 0.0, 1.0)
    roughness = np.clip(0.38 + wear * 0.20, 0.20, 0.82)
    ao = np.clip(0.45 + 0.55 * seam, 0.25, 1.0)
    save_pbr_set("warning_orange", albedo, height, metallic, roughness, ao, normal_strength=3.2)


def build_floor_grating(size: int = 1024):
    yy, xx = np.mgrid[0:size, 0:size]
    cell = 48
    fx = (xx % cell) / float(cell) - 0.5
    fy = (yy % cell) / float(cell) - 0.5
    bar = ((np.abs(fx) > 0.32) | (np.abs(fy) > 0.32)).astype(np.float32)
    diag = (np.abs(np.abs(fx + fy) - 0.35) < 0.08).astype(np.float32)
    metal_mask = np.clip(np.maximum(bar, diag), 0.0, 1.0)

    brush = brushed_noise(size, seed=105)
    m_col = np.array([0.28, 0.34, 0.42], dtype=np.float32) * (0.8 + 0.35 * brush[..., None])
    gap_col = np.array([0.03, 0.05, 0.08], dtype=np.float32)
    albedo = m_col * metal_mask[..., None] + gap_col * (1.0 - metal_mask[..., None])

    height = metal_mask * 0.85 + brush * 0.10
    metallic = metal_mask * 0.88
    roughness = np.clip(0.34 + (1.0 - metal_mask) * 0.50 + brush * 0.12, 0.20, 0.95)
    ao = np.clip(0.25 + metal_mask * 0.75, 0.20, 1.0)
    save_pbr_set("floor_grating", albedo, height, metallic, roughness, ao, normal_strength=4.5)


def build_foundry_floor(size: int = 2048):
    brush = brushed_noise(size, seed=120)
    wear = fbm_noise(size, octaves=5, seed=121)
    seam, bolts = draw_panel_seams_and_bolts(size, divisions=8, bolt_step=128)

    # Dark metallic deck tiles with subtle wet specular puddles + cyan recessed conduits
    base = 0.14 + brush * 0.06 + wear * 0.05
    base *= (0.48 + 0.52 * seam)
    albedo = np.stack([base * 0.85, base * 0.96, base * 1.14], axis=-1)

    # Subtle recessed cyan deck conduits every 1024px so lane highlights pop cleanly
    emissive = np.zeros_like(albedo)
    yy, xx = np.mgrid[0:size, 0:size]
    conduit = ((xx % 1024 >= 510) & (xx % 1024 <= 514)) | ((yy % 1024 >= 510) & (yy % 1024 <= 514))
    conduit &= ((xx % 1024 > 64) & (xx % 1024 < 960) & (yy % 1024 > 64) & (yy % 1024 < 960))
    emissive[conduit] = np.array([0.0, 0.14, 0.20], dtype=np.float32)
    albedo[conduit] = np.array([0.08, 0.22, 0.28], dtype=np.float32)

    height = seam * 0.72 + bolts * 0.20 + brush * 0.06
    metallic = np.clip(0.74 - (1.0 - seam) * 0.20, 0.2, 0.95)
    puddle = np.clip((wear - 0.56) * 2.2, 0.0, 0.35)
    roughness = np.clip(0.38 - puddle + (1.0 - seam) * 0.25, 0.14, 0.88)
    ao = np.clip(0.35 + 0.65 * seam, 0.2, 1.0)
    save_pbr_set("foundry_floor", albedo, height, metallic, roughness, ao, emissive=emissive, normal_strength=3.8)


def build_team_banner(mat_name: str, color_rgb: tuple[float, float, float]):
    w, h = 512, 1024
    img = Image.new("RGB", (w, h), (14, 20, 32))
    em = Image.new("RGB", (w, h), (0, 0, 0))
    d = ImageDraw.Draw(img)
    ed = ImageDraw.Draw(em)

    col_255 = tuple(int(c * 255) for c in color_rgb)
    dark_255 = tuple(max(24, int(c * 175)) for c in color_rgb)
    d.rectangle([0, 0, w, h], fill=dark_255)
    # Border framing
    d.rectangle([16, 16, w - 16, h - 16], outline=col_255, width=10)
    ed.rectangle([16, 16, w - 16, h - 16], outline=col_255, width=8)

    # Stylized winged drone emblem
    cx, cy = w // 2, int(h * 0.42)
    pts_l = [(cx - 24, cy), (cx - 170, cy - 75), (cx - 135, cy + 12), (cx - 42, cy + 32)]
    pts_r = [(cx + 24, cy), (cx + 170, cy - 75), (cx + 135, cy + 12), (cx + 42, cy + 32)]
    core = [(cx, cy - 55), (cx + 32, cy), (cx, cy + 68), (cx - 32, cy)]
    for poly in (pts_l, pts_r, core):
        d.polygon(poly, fill=(230, 246, 255))
        ed.polygon(poly, fill=col_255)

    # Subtle cloth weave
    yy, xx = np.mgrid[0:h, 0:w]
    weave = (np.sin(xx * 0.7) * 0.5 + 0.5) * 0.08 + (np.sin(yy * 0.5) * 0.5 + 0.5) * 0.08
    albedo = np.clip(np.asarray(img, dtype=np.float32) / 255.0 - weave[..., None], 0.0, 1.0)
    emissive = np.asarray(em, dtype=np.float32) / 255.0 * 0.85
    height = 0.5 + weave * 2.0
    metallic = np.full((h, w), 0.12, dtype=np.float32)
    roughness = np.full((h, w), 0.76, dtype=np.float32)
    ao = np.ones((h, w), dtype=np.float32)
    save_pbr_set(mat_name, albedo, height, metallic, roughness, ao, emissive=emissive, normal_strength=2.0)


def build_control_panel(size: int = 1024):
    img = Image.new("RGB", (size, size), (12, 22, 36))
    em = Image.new("RGB", (size, size), (0, 0, 0))
    d = ImageDraw.Draw(img)
    ed = ImageDraw.Draw(em)
    d.rectangle([20, 20, size - 20, size - 20], outline=(0, 217, 255), width=8)
    ed.rectangle([20, 20, size - 20, size - 20], outline=(0, 217, 255), width=6)
    # Reactor telemetry rings & bars
    ed.ellipse([120, 120, 520, 520], outline=(0, 217, 255), width=12)
    ed.ellipse([190, 190, 450, 450], outline=(152, 91, 255), width=10)
    for i in range(6):
        y = 140 + i * 64
        w_bar = 180 + ((i * 97) % 190)
        col = (0, 217, 255) if i % 2 == 0 else (255, 176, 32)
        ed.rectangle([580, y, 580 + w_bar, y + 30], fill=col)
    for i in range(10):
        x = 120 + i * 82
        h_bar = 120 + ((i * 73) % 240)
        ed.rectangle([x, 900 - h_bar, x + 52, 900], fill=(0, 185, 230))
    albedo = np.asarray(img, dtype=np.float32) / 255.0
    emissive = np.asarray(em, dtype=np.float32) / 255.0
    height = np.full((size, size), 0.5, dtype=np.float32)
    metallic = np.full((size, size), 0.25, dtype=np.float32)
    roughness = np.full((size, size), 0.18, dtype=np.float32)
    ao = np.ones((size, size), dtype=np.float32)
    save_pbr_set("control_panel", albedo, height, metallic, roughness, ao, emissive=emissive, normal_strength=1.5)


def build_rubber_and_glass():
    sz = 512
    n = fbm_noise(sz, octaves=5, seed=201)
    albedo_r = np.stack([0.05 + n * 0.03, 0.055 + n * 0.03, 0.065 + n * 0.03], axis=-1)
    save_pbr_set("rubber", albedo_r, n, np.zeros((sz, sz), np.float32),
                 np.full((sz, sz), 0.88, np.float32), np.ones((sz, sz), np.float32), normal_strength=2.4)

    g_noise = brushed_noise(sz, seed=202)
    albedo_g = np.stack([0.12 + g_noise * 0.06, 0.42 + g_noise * 0.10, 0.55 + g_noise * 0.12], axis=-1)
    save_pbr_set("glass", albedo_g, g_noise * 0.2, np.full((sz, sz), 0.1, np.float32),
                 np.full((sz, sz), 0.08, np.float32), np.ones((sz, sz), np.float32), normal_strength=1.2)


def main():
    os.makedirs(OUT_DIR, exist_ok=True)
    print("Generating procedural PBR texture sets...")
    build_titanium_armor(1024)
    build_dark_gunmetal(1024)
    build_painted_steel(1024)
    build_carbon_fiber(1024)
    build_industrial_concrete(1024)
    build_hazard_stripes(1024)
    build_warning_orange(1024)
    build_floor_grating(1024)
    build_foundry_floor(2048)
    build_team_banner("team_banner_blue", (0.000, 0.851, 1.000))
    build_team_banner("team_banner_red",  (1.000, 0.212, 0.365))
    build_control_panel(1024)
    build_rubber_and_glass()
    print("Done generating PBR textures.")


if __name__ == "__main__":
    main()
