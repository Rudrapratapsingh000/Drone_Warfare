#!/usr/bin/env python3
"""
Automated Hard-Surface 3D Asset Production Pipeline for DRONE WARFARE.
Generates multi-material Wavefront OBJ + MTL models with bevelled armor,
UV coordinates, crease/smooth normals, and animated sub-object groups.

Targets:
  assets/models/drones/phantom.obj
  assets/models/drones/vanguard.obj
  assets/models/drones/titan.obj
  assets/models/environment/*.obj
"""

import os
import math
import numpy as np

DRONE_DIR = os.path.join("assets", "models", "drones")
ENV_DIR = os.path.join("assets", "models", "environment")


def rot_matrix(rx=0.0, ry=0.0, rz=0.0):
    cx, sx = math.cos(rx), math.sin(rx)
    cy, sy = math.cos(ry), math.sin(ry)
    cz, sz = math.cos(rz), math.sin(rz)
    mx = np.array([[1, 0, 0], [0, cx, -sx], [0, sx, cx]], dtype=np.float64)
    my = np.array([[cy, 0, sy], [0, 1, 0], [-sy, 0, cy]], dtype=np.float64)
    mz = np.array([[cz, -sz, 0], [sz, cz, 0], [0, 0, 1]], dtype=np.float64)
    return mz @ my @ mx


class ObjBuilder:
    def __init__(self, name: str):
        self.name = name
        self.groups: dict[str, dict[str, list]] = {}

    def _bucket(self, group: str, mat: str):
        g = self.groups.setdefault(group, {})
        return g.setdefault(mat, [])

    @staticmethod
    def _box_uv(p: np.ndarray, n: np.ndarray, scale: float = 0.65) -> tuple[float, float]:
        ax, ay, az = abs(n[0]), abs(n[1]), abs(n[2])
        if ay >= ax and ay >= az:
            return (p[0] * scale + 0.5, p[2] * scale + 0.5)
        elif ax >= ay and ax >= az:
            return (p[2] * scale + 0.5, p[1] * scale + 0.5)
        else:
            return (p[0] * scale + 0.5, p[1] * scale + 0.5)

    def add_tri(self, group: str, mat: str, p0, p1, p2,
                n0=None, n1=None, n2=None, uv0=None, uv1=None, uv2=None, uv_scale=0.65):
        p0 = np.asarray(p0, dtype=np.float64)
        p1 = np.asarray(p1, dtype=np.float64)
        p2 = np.asarray(p2, dtype=np.float64)
        e1 = p1 - p0
        e2 = p2 - p0
        fn = np.cross(e1, e2)
        ln = np.linalg.norm(fn)
        if ln < 1e-9:
            return
        fn /= ln
        n0 = fn if n0 is None else np.asarray(n0, dtype=np.float64)
        n1 = fn if n1 is None else np.asarray(n1, dtype=np.float64)
        n2 = fn if n2 is None else np.asarray(n2, dtype=np.float64)
        uv0 = self._box_uv(p0, fn, uv_scale) if uv0 is None else uv0
        uv1 = self._box_uv(p1, fn, uv_scale) if uv1 is None else uv1
        uv2 = self._box_uv(p2, fn, uv_scale) if uv2 is None else uv2
        self._bucket(group, mat).append(((p0, uv0, n0), (p1, uv1, n1), (p2, uv2, n2)))

    def add_quad(self, group: str, mat: str, p0, p1, p2, p3,
                 n0=None, n1=None, n2=None, n3=None,
                 uv0=None, uv1=None, uv2=None, uv3=None, uv_scale=0.65):
        self.add_tri(group, mat, p0, p1, p2, n0, n1, n2, uv0, uv1, uv2, uv_scale)
        self.add_tri(group, mat, p0, p2, p3, n0, n2, n3, uv0, uv2, uv3, uv_scale)

    def add_transformed_box(self, group: str, mat: str, center, half_ext,
                            rot=(0.0, 0.0, 0.0), bevel=0.0, uv_scale=0.65):
        hx, hy, hz = half_ext
        R = rot_matrix(*rot)
        c = np.asarray(center, dtype=np.float64)

        def xf(pt):
            return c + R @ np.asarray(pt, dtype=np.float64)

        if bevel <= 1e-5:
            pts = [
                (-hx, -hy,  hz), ( hx, -hy,  hz), ( hx,  hy,  hz), (-hx,  hy,  hz),
                (-hx, -hy, -hz), ( hx, -hy, -hz), ( hx,  hy, -hz), (-hx,  hy, -hz),
            ]
            p = [xf(v) for v in pts]
            faces = [(0,1,2,3), (5,4,7,6), (1,5,6,2), (4,0,3,7), (3,2,6,7), (4,5,1,0)]
            for a, b, cc, d in faces:
                self.add_quad(group, mat, p[a], p[b], p[cc], p[d], uv_scale=uv_scale)
            return

        bx = min(bevel, hx * 0.42)
        by = min(bevel, hy * 0.42)
        bz = min(bevel, hz * 0.42)
        ix, iy, iz = hx - bx, hy - by, hz - bz
        # 6 main inset faces
        self.add_quad(group, mat, xf((-ix,-iy, hz)), xf(( ix,-iy, hz)), xf(( ix, iy, hz)), xf((-ix, iy, hz)), uv_scale=uv_scale)
        self.add_quad(group, mat, xf(( ix,-iy,-hz)), xf((-ix,-iy,-hz)), xf((-ix, iy,-hz)), xf(( ix, iy,-hz)), uv_scale=uv_scale)
        self.add_quad(group, mat, xf(( hx,-iy, iz)), xf(( hx,-iy,-iz)), xf(( hx, iy,-iz)), xf(( hx, iy, iz)), uv_scale=uv_scale)
        self.add_quad(group, mat, xf((-hx,-iy,-iz)), xf((-hx,-iy, iz)), xf((-hx, iy, iz)), xf((-hx, iy,-iz)), uv_scale=uv_scale)
        self.add_quad(group, mat, xf((-ix, hy, iz)), xf(( ix, hy, iz)), xf(( ix, hy,-iz)), xf((-ix, hy,-iz)), uv_scale=uv_scale)
        self.add_quad(group, mat, xf((-ix,-hy,-iz)), xf(( ix,-hy,-iz)), xf(( ix,-hy, iz)), xf((-ix,-hy, iz)), uv_scale=uv_scale)
        # 12 chamfered edges
        self.add_quad(group, mat, xf((-ix, iy, hz)), xf(( ix, iy, hz)), xf(( ix, hy, iz)), xf((-ix, hy, iz)), uv_scale=uv_scale)
        self.add_quad(group, mat, xf(( ix, iy,-hz)), xf((-ix, iy,-hz)), xf((-ix, hy,-iz)), xf(( ix, hy,-iz)), uv_scale=uv_scale)
        self.add_quad(group, mat, xf(( hx, iy, iz)), xf(( hx, iy,-iz)), xf(( ix, hy,-iz)), xf(( ix, hy, iz)), uv_scale=uv_scale)
        self.add_quad(group, mat, xf((-hx, iy,-iz)), xf((-hx, iy, iz)), xf((-ix, hy, iz)), xf((-ix, hy,-iz)), uv_scale=uv_scale)
        self.add_quad(group, mat, xf((-ix,-hy, iz)), xf(( ix,-hy, iz)), xf(( ix,-iy, hz)), xf((-ix,-iy, hz)), uv_scale=uv_scale)
        self.add_quad(group, mat, xf(( ix,-hy,-iz)), xf((-ix,-hy,-iz)), xf((-ix,-iy,-hz)), xf(( ix,-iy,-hz)), uv_scale=uv_scale)
        self.add_quad(group, mat, xf(( ix,-hy, iz)), xf(( ix,-hy,-iz)), xf(( hx,-iy,-iz)), xf(( hx,-iy, iz)), uv_scale=uv_scale)
        self.add_quad(group, mat, xf((-ix,-hy,-iz)), xf((-ix,-hy, iz)), xf((-hx,-iy, iz)), xf((-hx,-iy,-iz)), uv_scale=uv_scale)
        self.add_quad(group, mat, xf(( ix,-iy, hz)), xf(( hx,-iy, iz)), xf(( hx, iy, iz)), xf(( ix, iy, hz)), uv_scale=uv_scale)
        self.add_quad(group, mat, xf((-hx,-iy, iz)), xf((-ix,-iy, hz)), xf((-ix, iy, hz)), xf((-hx, iy, iz)), uv_scale=uv_scale)
        self.add_quad(group, mat, xf(( hx,-iy,-iz)), xf(( ix,-iy,-hz)), xf(( ix, iy,-hz)), xf(( hx, iy,-iz)), uv_scale=uv_scale)
        self.add_quad(group, mat, xf((-ix,-iy,-hz)), xf((-hx,-iy,-iz)), xf((-hx, iy,-iz)), xf((-ix, iy,-hz)), uv_scale=uv_scale)
        # 8 corner tris
        self.add_tri(group, mat, xf(( ix, iy, hz)), xf(( hx, iy, iz)), xf(( ix, hy, iz)), uv_scale=uv_scale)
        self.add_tri(group, mat, xf((-hx, iy, iz)), xf((-ix, iy, hz)), xf((-ix, hy, iz)), uv_scale=uv_scale)
        self.add_tri(group, mat, xf(( hx, iy,-iz)), xf(( ix, iy,-hz)), xf(( ix, hy,-iz)), uv_scale=uv_scale)
        self.add_tri(group, mat, xf((-ix, iy,-hz)), xf((-hx, iy,-iz)), xf((-ix, hy,-iz)), uv_scale=uv_scale)
        self.add_tri(group, mat, xf(( hx,-iy, iz)), xf(( ix,-iy, hz)), xf(( ix,-hy, iz)), uv_scale=uv_scale)
        self.add_tri(group, mat, xf((-ix,-iy, hz)), xf((-hx,-iy, iz)), xf((-ix,-hy, iz)), uv_scale=uv_scale)
        self.add_tri(group, mat, xf(( ix,-iy,-hz)), xf(( hx,-iy,-iz)), xf(( ix,-hy,-iz)), uv_scale=uv_scale)
        self.add_tri(group, mat, xf((-hx,-iy,-iz)), xf((-ix,-iy,-hz)), xf((-ix,-hy,-iz)), uv_scale=uv_scale)

    def add_lofted_polygon(self, group: str, mat: str, stations: list[tuple[float, list[tuple[float, float]]]],
                           cap_front: bool = True, cap_back: bool = True, uv_scale=0.65):
        """
        stations: list of (z, [(x0, y0), (x1, y1), ...]) with same ring count.
        Automatically ensures outward CCW winding relative to station centroid.
        """
        n = len(stations[0][1])
        mid_z, mid_ring = stations[len(stations) // 2]
        area = sum(mid_ring[i][0] * mid_ring[(i + 1) % n][1] - mid_ring[(i + 1) % n][0] * mid_ring[i][1] for i in range(n))
        # For outward normals when z0 < z1: ring must be CCW around +Z (area > 0)
        fixed_stations = [(z, list(reversed(r)) if area < 0 else list(r)) for z, r in stations]

        for s in range(len(fixed_stations) - 1):
            z0, r0 = fixed_stations[s]
            z1, r1 = fixed_stations[s + 1]
            for i in range(n):
                j = (i + 1) % n
                p0 = (r0[i][0], r0[i][1], z0)
                p1 = (r0[j][0], r0[j][1], z0)
                p2 = (r1[j][0], r1[j][1], z1)
                p3 = (r1[i][0], r1[i][1], z1)
                self.add_quad(group, mat, p0, p1, p2, p3, uv_scale=uv_scale)

        if cap_front:
            zf, rf = fixed_stations[0]
            cx = sum(p[0] for p in rf) / n
            cy = sum(p[1] for p in rf) / n
            for i in range(n):
                j = (i + 1) % n
                self.add_tri(group, mat, (cx, cy, zf), (rf[j][0], rf[j][1], zf), (rf[i][0], rf[i][1], zf), uv_scale=uv_scale)
        if cap_back:
            zb, rb = fixed_stations[-1]
            cx = sum(p[0] for p in rb) / n
            cy = sum(p[1] for p in rb) / n
            for i in range(n):
                j = (i + 1) % n
                self.add_tri(group, mat, (cx, cy, zb), (rb[i][0], rb[i][1], zb), (rb[j][0], rb[j][1], zb), uv_scale=uv_scale)

    def add_cylinder(self, group: str, mat: str, center, r_bot: float, r_top: float, height: float,
                     slices: int = 24, rot=(0.0, 0.0, 0.0), capped: bool = True, arc_frac: float = 1.0,
                     start_angle: float = 0.0, uv_scale: float = 0.65):
        R = rot_matrix(*rot)
        c = np.asarray(center, dtype=np.float64)
        hh = height * 0.5
        steps = max(3, int(slices * arc_frac))
        total = 2.0 * math.pi * arc_frac

        def pt(r, y, ang):
            return c + R @ np.array([r * math.cos(ang), y, r * math.sin(ang)], dtype=np.float64)

        def nrm(ang, slope):
            v = np.array([math.cos(ang), slope, math.sin(ang)], dtype=np.float64)
            v /= np.linalg.norm(v)
            return R @ v

        slope = (r_bot - r_top) / max(height, 1e-4)
        for i in range(steps):
            a0 = start_angle + total * (i / steps)
            a1 = start_angle + total * ((i + 1) / steps)
            u0, u1 = i / steps, (i + 1) / steps
            b0, b1 = pt(r_bot, -hh, a0), pt(r_bot, -hh, a1)
            t0, t1 = pt(r_top,  hh, a0), pt(r_top,  hh, a1)
            n0, n1 = nrm(a0, slope), nrm(a1, slope)
            # Outward CCW winding: b1 -> b0 -> t0 -> t1
            self.add_quad(group, mat, b1, b0, t0, t1, n1, n0, n0, n1,
                          (u1, 0.0), (u0, 0.0), (u0, 1.0), (u1, 1.0))
            if capped:
                if r_top > 1e-4:
                    self.add_tri(group, mat, pt(0, hh, 0), t1, t0, uv_scale=uv_scale)
                if r_bot > 1e-4:
                    self.add_tri(group, mat, pt(0, -hh, 0), b0, b1, uv_scale=uv_scale)

    def add_hollow_ring(self, group: str, mat: str, center, r_in: float, r_out: float,
                        height: float, segments: int = 32, rot=(0.0, 0.0, 0.0),
                        arc_start: float = 0.0, arc_span: float = 2.0 * math.pi, uv_scale=0.65):
        R = rot_matrix(*rot)
        c = np.asarray(center, dtype=np.float64)
        hh = height * 0.5
        steps = max(2, int(segments * abs(arc_span) / (2.0 * math.pi)))

        def pt(r, y, a):
            return c + R @ np.array([r * math.cos(a), y, r * math.sin(a)], dtype=np.float64)

        for i in range(steps):
            a0 = arc_start + arc_span * (i / steps)
            a1 = arc_start + arc_span * ((i + 1) / steps)
            i0t, o0t, o1t, i1t = pt(r_in, hh, a0), pt(r_out, hh, a0), pt(r_out, hh, a1), pt(r_in, hh, a1)
            i0b, o0b, o1b, i1b = pt(r_in,-hh, a0), pt(r_out,-hh, a0), pt(r_out,-hh, a1), pt(r_in,-hh, a1)
            # Top (+Y) & Bottom (-Y)
            self.add_quad(group, mat, o0t, o1t, i1t, i0t, uv_scale=uv_scale)
            self.add_quad(group, mat, i0b, i1b, o1b, o0b, uv_scale=uv_scale)
            n_out0 = R @ np.array([math.cos(a0), 0, math.sin(a0)])
            n_out1 = R @ np.array([math.cos(a1), 0, math.sin(a1)])
            # Outer (+radial) & Inner (-radial)
            self.add_quad(group, mat, o1b, o0b, o0t, o1t, n_out1, n_out0, n_out0, n_out1, uv_scale=uv_scale)
            self.add_quad(group, mat, i0b, i1b, i1t, i0t, -n_out0, -n_out1, -n_out1, -n_out0, uv_scale=uv_scale)
        if abs(arc_span) < 2.0 * math.pi - 1e-3:
            self.add_quad(group, mat, pt(r_out,-hh,arc_start), pt(r_in,-hh,arc_start), pt(r_in,hh,arc_start), pt(r_out,hh,arc_start), uv_scale=uv_scale)
            ae = arc_start + arc_span
            self.add_quad(group, mat, pt(r_in,-hh,ae), pt(r_out,-hh,ae), pt(r_out,hh,ae), pt(r_in,hh,ae), uv_scale=uv_scale)

    def add_torus(self, group: str, mat: str, center, major_r: float, minor_r: float,
                  maj_seg: int = 32, min_seg: int = 12, rot=(0.0, 0.0, 0.0)):
        R = rot_matrix(*rot)
        c = np.asarray(center, dtype=np.float64)
        for i in range(maj_seg):
            u0, u1 = i / maj_seg, (i + 1) / maj_seg
            t0, t1 = u0 * 2.0 * math.pi, u1 * 2.0 * math.pi
            for j in range(min_seg):
                v0, v1 = j / min_seg, (j + 1) / min_seg
                p0, p1 = v0 * 2.0 * math.pi, v1 * 2.0 * math.pi

                def vt(t, p):
                    ct, st = math.cos(t), math.sin(t)
                    cp, sp = math.cos(p), math.sin(p)
                    r = major_r + minor_r * cp
                    pos = c + R @ np.array([r * ct, minor_r * sp, r * st])
                    nrm = R @ np.array([cp * ct, sp, cp * st])
                    return pos, nrm

                a, na = vt(t0, p0)
                b, nb = vt(t1, p0)
                cc, nc = vt(t1, p1)
                d, nd = vt(t0, p1)
                # Outward CCW winding: b -> a -> d -> cc
                self.add_quad(group, mat, b, a, d, cc, nb, na, nd, nc,
                              (u1, v0), (u0, v0), (u0, v1), (u1, v1))

    def add_sphere(self, group: str, mat: str, center, radius: float,
                   sectors: int = 18, stacks: int = 12, scale=(1.0, 1.0, 1.0)):
        c = np.asarray(center, dtype=np.float64)
        sc = np.asarray(scale, dtype=np.float64)
        for i in range(stacks):
            v0, v1 = i / stacks, (i + 1) / stacks
            phi0 = math.pi * 0.5 - v0 * math.pi
            phi1 = math.pi * 0.5 - v1 * math.pi
            for j in range(sectors):
                u0, u1 = j / sectors, (j + 1) / sectors
                th0, th1 = u0 * 2.0 * math.pi, u1 * 2.0 * math.pi

                def sv(phi, th):
                    n = np.array([math.cos(phi) * math.cos(th), math.sin(phi), math.cos(phi) * math.sin(th)])
                    return c + n * radius * sc, n / np.linalg.norm(n)

                p00, n00 = sv(phi0, th0)
                p01, n01 = sv(phi0, th1)
                p10, n10 = sv(phi1, th0)
                p11, n11 = sv(phi1, th1)
                if i != 0:
                    self.add_tri(group, mat, p00, p01, p10, n00, n01, n10, (u0, v0), (u1, v0), (u0, v1))
                if i != stacks - 1:
                    self.add_tri(group, mat, p01, p11, p10, n01, n11, n10, (u1, v0), (u1, v1), (u0, v1))

    def add_prism_extrude(self, group: str, mat: str, profile_xz, height: float,
                          offset=(0.0, 0.0, 0.0), rot=(0.0, 0.0, 0.0), uv_scale=0.65):
        R = rot_matrix(*rot)
        off = np.asarray(offset, dtype=np.float64)
        hh = height * 0.5
        n = len(profile_xz)
        # Ensure CCW
        area = sum(profile_xz[i][0] * profile_xz[(i + 1) % n][1] - profile_xz[(i + 1) % n][0] * profile_xz[i][1] for i in range(n))
        pts = list(reversed(profile_xz)) if area > 0 else list(profile_xz)
        cx = sum(p[0] for p in pts) / n
        cz = sum(p[1] for p in pts) / n

        def xf(x, y, z):
            return off + R @ np.array([x, y, z], dtype=np.float64)

        for i in range(n):
            j = (i + 1) % n
            x0, z0 = pts[i]
            x1, z1 = pts[j]
            self.add_tri(group, mat, xf(cx, hh, cz), xf(x0, hh, z0), xf(x1, hh, z1), uv_scale=uv_scale)
            self.add_tri(group, mat, xf(cx,-hh, cz), xf(x1,-hh, z1), xf(x0,-hh, z0), uv_scale=uv_scale)
            self.add_quad(group, mat, xf(x0,-hh,z0), xf(x1,-hh,z1), xf(x1,hh,z1), xf(x0,hh,z0), uv_scale=uv_scale)

    def add_bolts_row(self, group: str, mat: str, start, end, count: int, radius: float = 0.013, height: float = 0.010):
        s = np.asarray(start, dtype=np.float64)
        e = np.asarray(end, dtype=np.float64)
        for i in range(count):
            t = i / max(1, count - 1) if count > 1 else 0.5
            p = s * (1.0 - t) + e * t
            self.add_cylinder(group, mat, p, radius, radius * 0.85, height, slices=6)

    def write_obj(self, path: str, mtl_name: str = "materials.mtl"):
        os.makedirs(os.path.dirname(path), exist_ok=True)
        pos_map, uv_map, nrm_map = {}, {}, {}
        positions, uvs, normals = [], [], []

        def intern_pos(v):
            k = (round(v[0], 5), round(v[1], 5), round(v[2], 5))
            if k not in pos_map:
                positions.append(k)
                pos_map[k] = len(positions)
            return pos_map[k]

        def intern_uv(v):
            k = (round(v[0], 5), round(v[1], 5))
            if k not in uv_map:
                uvs.append(k)
                uv_map[k] = len(uvs)
            return uv_map[k]

        def intern_nrm(v):
            k = (round(v[0], 5), round(v[1], 5), round(v[2], 5))
            if k not in nrm_map:
                normals.append(k)
                nrm_map[k] = len(normals)
            return nrm_map[k]

        # Pre-register all vertices
        indexed_groups = {}
        total_tris = 0
        for gname, mats in self.groups.items():
            indexed_groups[gname] = {}
            for mat, tris in mats.items():
                out_tris = []
                for v0, v1, v2 in tris:
                    f0 = (intern_pos(v0[0]), intern_uv(v0[1]), intern_nrm(v0[2]))
                    f1 = (intern_pos(v1[0]), intern_uv(v1[1]), intern_nrm(v1[2]))
                    f2 = (intern_pos(v2[0]), intern_uv(v2[1]), intern_nrm(v2[2]))
                    out_tris.append((f0, f1, f2))
                    total_tris += 1
                indexed_groups[gname][mat] = out_tris

        with open(path, "w", encoding="utf-8") as f:
            f.write(f"# DRONE WARFARE Asset: {self.name} ({total_tris} triangles)\n")
            f.write(f"mtllib {mtl_name}\n")
            for x, y, z in positions:
                f.write(f"v {x:.5f} {y:.5f} {z:.5f}\n")
            for u, v in uvs:
                f.write(f"vt {u:.5f} {v:.5f}\n")
            for nx, ny, nz in normals:
                f.write(f"vn {nx:.5f} {ny:.5f} {nz:.5f}\n")
            for gname, mats in indexed_groups.items():
                f.write(f"o {gname}\n")
                for mat, tris in mats.items():
                    f.write(f"usemtl {mat}\n")
                    for f0, f1, f2 in tris:
                        f.write(f"f {f0[0]}/{f0[1]}/{f0[2]} {f1[0]}/{f1[1]}/{f1[2]} {f2[0]}/{f2[1]}/{f2[2]}\n")
        print(f"  [Model] {path} -> {len(positions)} verts, {total_tris} tris, groups={list(self.groups.keys())}")


# ============================================================================
# 1. PHANTOM DRONE (Scout - Ref Sheet 06)
# ============================================================================
def build_phantom():
    b = ObjBuilder("Phantom")
    # Aerodynamic pointed multi-station lofted fuselage (-Z nose to +Z tail)
    st6 = [
        (-1.28, [(0.00,  0.00), (0.06, -0.02), (0.04, -0.06), (0.00, -0.07), (-0.04, -0.06), (-0.06, -0.02)]),
        (-0.88, [(0.00,  0.14), (0.22,  0.03), (0.17, -0.14), (0.00, -0.16), (-0.17, -0.14), (-0.22,  0.03)]),
        (-0.36, [(0.00,  0.22), (0.36,  0.06), (0.29, -0.16), (0.00, -0.19), (-0.29, -0.16), (-0.36,  0.06)]),
        ( 0.25, [(0.00,  0.20), (0.37,  0.05), (0.28, -0.15), (0.00, -0.17), (-0.28, -0.15), (-0.37,  0.05)]),
        ( 0.86, [(0.00,  0.13), (0.23,  0.02), (0.16, -0.10), (0.00, -0.12), (-0.16, -0.10), (-0.23,  0.02)]),
        ( 1.08, [(0.00,  0.07), (0.11,  0.01), (0.08, -0.06), (0.00, -0.07), (-0.08, -0.06), (-0.11,  0.01)]),
    ]
    b.add_lofted_polygon("chassis", "titanium_armor", st6)

    # Sleek conformal dorsal armor carapace + carbon spine + micro-rivets
    b.add_transformed_box("chassis", "titanium_armor", (0.0, 0.21, -0.14), (0.15, 0.032, 0.44), bevel=0.022)
    b.add_transformed_box("chassis", "dark_gunmetal",  (0.0, 0.175,  0.44), (0.13, 0.032, 0.24), bevel=0.018)
    b.add_transformed_box("chassis", "carbon_fiber",   (0.0, 0.238, -0.12), (0.075, 0.012, 0.34), bevel=0.008)
    # Dark canopy sensor visor & subtle flush orange nose accent
    b.add_transformed_box("chassis", "dark_gunmetal",  (0.0, 0.095, -0.78), (0.095, 0.018, 0.16), rot=(0.35, 0, 0), bevel=0.006)
    b.add_transformed_box("chassis", "warning_orange", (0.0, 0.070, -0.94), (0.040, 0.008, 0.07), rot=(0.28, 0, 0))
    b.add_bolts_row("chassis", "dark_gunmetal", (-0.10, 0.242, -0.46), (-0.10, 0.242, 0.20), 6)
    b.add_bolts_row("chassis", "dark_gunmetal", ( 0.10, 0.242, -0.46), ( 0.10, 0.242, 0.20), 6)

    # Recessed chin circular cyan sensor core + dark collar
    b.add_cylinder("chassis", "dark_gunmetal", (0.0, -0.08, -0.94), 0.15, 0.17, 0.18, slices=20, rot=(math.pi * 0.5, 0, 0))
    b.add_cylinder("core_glow", "emissive_team", (0.0, -0.08, -1.01), 0.115, 0.115, 0.06, slices=20, rot=(math.pi * 0.5, 0, 0))

    # Swept mechanical delta wings + glowing cyan leading strips + flush orange root accent
    for side in (-1.0, 1.0):
        wing_pts = [
            (side * 0.28, -0.36),
            (side * 1.62,  0.48),
            (side * 1.44,  0.70),
            (side * 0.34,  0.34),
        ]
        b.add_prism_extrude("chassis", "titanium_armor", wing_pts, 0.055, offset=(0.0, -0.01, 0.0))
        # Dark mechanical root joint
        b.add_transformed_box("chassis", "dark_gunmetal", (side * 0.42, -0.01, 0.02), (0.14, 0.06, 0.26), bevel=0.018)
        # Wingtip cyan energy strip embedded flush along swept leading edge
        b.add_transformed_box("core_glow", "emissive_team", (side * 1.02, -0.008, 0.12), (0.56, 0.020, 0.036),
                              rot=(0.0, -side * 0.54, 0.0), bevel=0.006)
        # Flush orange wing root stripe
        b.add_transformed_box("chassis", "warning_orange", (side * 0.80, 0.020, 0.12), (0.16, 0.008, 0.07),
                              rot=(0.0, -side * 0.54, 0.0))
        # Outward-canted upper tail stabilizer fin
        b.add_transformed_box("chassis", "dark_gunmetal", (side * 0.34, 0.28, 0.62), (0.024, 0.23, 0.28),
                              rot=(-0.38, 0.0, -side * 0.48), bevel=0.010)
        b.add_transformed_box("chassis", "warning_orange", (side * 0.44, 0.41, 0.72), (0.018, 0.05, 0.11),
                              rot=(-0.38, 0.0, -side * 0.48))

        # Compact cylindrical propulsion pods (tucked under wing roots)
        px, py, pz = side * 0.66, -0.05, 0.24
        b.add_cylinder("chassis", "dark_gunmetal", (px, py, pz), 0.20, 0.18, 0.64, slices=22, rot=(math.pi * 0.5, 0, 0))
        b.add_torus("chassis", "titanium_armor", (px, py, pz - 0.28), 0.19, 0.034, 22, 10, rot=(math.pi * 0.5, 0, 0))
        b.add_torus("core_glow", "emissive_team", (px, py, pz - 0.31), 0.145, 0.022, 22, 8, rot=(math.pi * 0.5, 0, 0))
        b.add_torus("core_glow", "emissive_team", (px, py, pz + 0.32), 0.15, 0.026, 22, 8, rot=(math.pi * 0.5, 0, 0))
        b.add_cylinder("core_glow", "emissive_team", (px, py, pz + 0.36), 0.11, 0.03, 0.14, slices=16, rot=(math.pi * 0.5, 0, 0))

        # Side ventilation grilles (3 cyan bars)
        for bar in (-0.032, 0.0, 0.032):
            b.add_transformed_box("core_glow", "emissive_team", (side * 0.44, -0.02 + bar, -0.24), (0.02, 0.011, 0.09))

        # Separate axial fan rotor group inside pod
        r_grp = "rotor_left" if side < 0 else "rotor_right"
        b.add_cylinder(r_grp, "dark_gunmetal", (0.0, 0.0, 0.0), 0.055, 0.055, 0.08, slices=12, rot=(math.pi * 0.5, 0, 0))
        for k in range(4):
            ang = k * (2.0 * math.pi / 4.0)
            b.add_transformed_box(r_grp, "titanium_armor", (0.0, 0.0, -0.10), (0.14, 0.020, 0.008), rot=(0.38, 0.0, ang))

    # Rear main thruster outlet
    b.add_cylinder("chassis", "dark_gunmetal", (0.0, 0.0, 1.05), 0.14, 0.10, 0.22, slices=16, rot=(math.pi * 0.5, 0, 0))
    b.add_cylinder("core_glow", "emissive_team", (0.0, 0.0, 1.15), 0.09, 0.03, 0.18, slices=14, rot=(math.pi * 0.5, 0, 0))

    # Underslung forward twin emitters
    for side in (-1.0, 1.0):
        b.add_cylinder("chassis", "dark_gunmetal", (side * 0.21, -0.14, -0.78), 0.032, 0.026, 0.38, slices=10, rot=(math.pi * 0.5, 0, 0))

    b.write_obj(os.path.join(DRONE_DIR, "phantom.obj"))


# ============================================================================
# 2. VANGUARD DRONE (Hero Assault - Ref Sheets 06, 07, 08)
# ============================================================================
def build_vanguard():
    b = ObjBuilder("Vanguard")
    # Angular hexagonal faceted central chassis with recessed front sensor aperture at z = -0.88
    st_hull = [
        (-0.88, [(0.00,  0.14), (0.28,  0.04), (0.24, -0.16), (0.00, -0.20), (-0.24, -0.16), (-0.28,  0.04)]),
        (-0.56, [(0.00,  0.26), (0.50,  0.14), (0.44, -0.20), (0.00, -0.26), (-0.44, -0.20), (-0.50,  0.14)]),
        ( 0.05, [(0.00,  0.29), (0.64,  0.14), (0.56, -0.22), (0.00, -0.28), (-0.56, -0.22), (-0.64,  0.14)]),
        ( 0.62, [(0.00,  0.24), (0.54,  0.10), (0.46, -0.18), (0.00, -0.22), (-0.46, -0.18), (-0.54,  0.10)]),
        ( 0.96, [(0.00,  0.14), (0.34,  0.04), (0.28, -0.12), (0.00, -0.14), (-0.28, -0.12), (-0.34,  0.04)]),
    ]
    b.add_lofted_polygon("chassis", "titanium_armor", st_hull)

    # Layered dorsal silver-titanium carapace + dark gunmetal underbody + carbon spine
    b.add_transformed_box("chassis", "titanium_armor", (0.0, 0.24, -0.02), (0.34, 0.08, 0.54), bevel=0.05)
    b.add_transformed_box("chassis", "dark_gunmetal",  (0.0,-0.21,  0.04), (0.40, 0.07, 0.56), bevel=0.04)
    b.add_transformed_box("chassis", "carbon_fiber",   (0.0, 0.325,  0.04), (0.16, 0.02, 0.40), bevel=0.01)
    # Sloped upper brow hood framing circular eye core
    b.add_transformed_box("chassis", "titanium_armor", (0.0, 0.16, -0.82), (0.24, 0.04, 0.20), rot=(0.28, 0, 0), bevel=0.02)
    b.add_bolts_row("chassis", "dark_gunmetal", (-0.24, 0.326, -0.40), (-0.24, 0.326, 0.34), 6)
    b.add_bolts_row("chassis", "dark_gunmetal", ( 0.24, 0.326, -0.40), ( 0.24, 0.326, 0.34), 6)

    # Large recessed circular cyan front core + bolted cowling CLEAR OF st_hull (z = -0.94..-1.07)
    b.add_cylinder("chassis", "dark_gunmetal",  (0.0, -0.02, -0.95), 0.23, 0.25, 0.20, slices=24, rot=(math.pi * 0.5, 0, 0))
    b.add_torus("chassis", "titanium_armor",    (0.0, -0.02, -1.04), 0.22, 0.042, 24, 10, rot=(math.pi * 0.5, 0, 0))
    b.add_cylinder("core_glow", "emissive_team",(0.0, -0.02, -1.02), 0.17, 0.17, 0.08, slices=24, rot=(math.pi * 0.5, 0, 0))

    # Hero Rear Armor & Propulsion Bay (prominent in 3rd-person view!)
    b.add_transformed_box("chassis", "titanium_armor", (0.0, 0.04, 0.88), (0.40, 0.18, 0.18), bevel=0.05)
    b.add_transformed_box("core_glow", "emissive_team", (0.0, 0.03, 1.03), (0.16, 0.045, 0.04))
    for side in (-1.0, 1.0):
        # Twin angled rear exhaust housings + cyan thruster cones
        b.add_cylinder("chassis", "dark_gunmetal", (side * 0.28, -0.05, 0.94), 0.15, 0.11, 0.32, slices=20,
                       rot=(math.pi * 0.5, side * 0.12, 0.0))
        b.add_torus("chassis", "titanium_armor", (side * 0.29, -0.05, 1.06), 0.12, 0.025, 20, 8,
                    rot=(math.pi * 0.5, side * 0.12, 0.0))
        b.add_cylinder("core_glow", "emissive_team", (side * 0.30, -0.05, 1.12), 0.095, 0.03, 0.20, slices=18,
                       rot=(math.pi * 0.5, side * 0.12, 0.0))

        # Flush chamfered orange accents on cheek armor slopes
        b.add_transformed_box("chassis", "warning_orange", (side * 0.31, 0.15, -0.50), (0.075, 0.009, 0.18),
                              rot=(0.24, -side * 0.36, -side * 0.28))

        # Side 3-bar illuminated cyan vent grilles
        b.add_transformed_box("chassis", "dark_gunmetal", (side * 0.56, 0.02, -0.22), (0.08, 0.10, 0.24), bevel=0.02)
        for bar in (-0.045, 0.0, 0.045):
            b.add_transformed_box("core_glow", "emissive_team", (side * 0.62, 0.02 + bar, -0.22), (0.025, 0.013, 0.14))

        # Angular upper stabilizer fins & lower ventral stabilizer fins
        b.add_transformed_box("chassis", "titanium_armor", (side * 0.44, 0.34, 0.34), (0.030, 0.25, 0.26),
                              rot=(-0.32, 0.0, -side * 0.34), bevel=0.015)
        b.add_transformed_box("chassis", "dark_gunmetal", (side * 0.34, -0.30, -0.18), (0.028, 0.20, 0.20),
                              rot=(0.25, 0.0, side * 0.48), bevel=0.012)
        b.add_transformed_box("chassis", "warning_orange", (side * 0.42, -0.40, -0.20), (0.012, 0.045, 0.12),
                              rot=(0.25, 0.0, side * 0.48))

        # Mechanical connecting arms & gimbal joints to circular hover thruster assemblies
        b.add_transformed_box("chassis", "dark_gunmetal", (side * 0.72, 0.02, 0.04), (0.26, 0.09, 0.16), bevel=0.025)
        b.add_cylinder("chassis", "titanium_armor", (side * 0.62, 0.02, 0.04), 0.11, 0.11, 0.22, slices=14, rot=(0, 0, math.pi * 0.5))
        b.add_transformed_box("chassis", "warning_orange", (side * 0.78, 0.112, 0.04), (0.055, 0.008, 0.11))

        # Symmetrical circular hover thruster assembly (x = ±1.18m)
        tx, ty, tz = side * 1.18, 0.02, 0.04
        b.add_hollow_ring("chassis", "titanium_armor", (tx, ty + 0.04, tz), 0.32, 0.48, 0.11, segments=32)
        b.add_hollow_ring("chassis", "dark_gunmetal",  (tx, ty - 0.05, tz), 0.31, 0.46, 0.08, segments=32)
        # 4 segmented glowing cyan ring arcs on underside/outer edge
        for seg in range(4):
            ang0 = seg * (math.pi * 0.5) + 0.18
            b.add_hollow_ring("core_glow", "emissive_team", (tx, ty - 0.08, tz), 0.36, 0.49, 0.045,
                              segments=24, arc_start=ang0, arc_span=math.pi * 0.32)
        # 4 radial stator arms inside thruster ring
        for st_ang in (0.0, math.pi * 0.5, math.pi, math.pi * 1.5):
            rx = tx + math.cos(st_ang) * 0.20
            rz = tz + math.sin(st_ang) * 0.20
            b.add_transformed_box("chassis", "dark_gunmetal", (rx, ty, rz), (0.15, 0.03, 0.04), rot=(0, -st_ang, 0))

        # Rotor blades
        r_grp = "rotor_left" if side < 0 else "rotor_right"
        b.add_cylinder(r_grp, "dark_gunmetal", (0.0, 0.0, 0.0), 0.09, 0.09, 0.10, slices=12)
        for k in range(4):
            ang = k * (math.pi * 0.5)
            b.add_transformed_box(r_grp, "titanium_armor", (math.cos(ang) * 0.18, 0.0, math.sin(ang) * 0.18),
                                  (0.13, 0.012, 0.045), rot=(0.24, -ang, 0.0))

        # Forward underslung twin pulse cannon pods
        b.add_transformed_box("chassis", "dark_gunmetal", (side * 0.36, -0.17, -0.56), (0.075, 0.065, 0.26), bevel=0.02)
        b.add_cylinder("chassis", "titanium_armor", (side * 0.36, -0.17, -0.80), 0.038, 0.032, 0.24, slices=12, rot=(math.pi * 0.5, 0, 0))

    b.write_obj(os.path.join(DRONE_DIR, "vanguard.obj"))


# ============================================================================
# 3. TITAN DRONE (Heavy Armored - Ref Sheet 06)
# ============================================================================
def build_titan():
    b = ObjBuilder("Titan")
    # Wide, heavy, chunky reinforced 8-sided chassis stopping cleanly at z = -0.92 behind recessed eye aperture
    st_heavy = [
        (-0.92, [(0.00,  0.22), (0.48,  0.14), (0.54, -0.16), (0.32, -0.28), (-0.32, -0.28), (-0.54, -0.16), (-0.48,  0.14)]),
        (-0.56, [(0.00,  0.34), (0.72,  0.24), (0.80, -0.14), (0.52, -0.34), (-0.52, -0.34), (-0.80, -0.14), (-0.72,  0.24)]),
        ( 0.10, [(0.00,  0.39), (0.86,  0.26), (0.92, -0.16), (0.60, -0.36), (-0.60, -0.36), (-0.92, -0.16), (-0.86,  0.26)]),
        ( 0.80, [(0.00,  0.34), (0.78,  0.22), (0.82, -0.14), (0.52, -0.32), (-0.52, -0.32), (-0.82, -0.14), (-0.78,  0.22)]),
        ( 1.18, [(0.00,  0.20), (0.52,  0.14), (0.54, -0.12), (0.34, -0.22), (-0.34, -0.22), (-0.54, -0.12), (-0.52,  0.14)]),
    ]
    b.add_lofted_polygon("chassis", "titanium_armor", st_heavy)

    # Heavy stepped dorsal armor blocks + recessed mechanical spine + rivets
    b.add_transformed_box("chassis", "titanium_armor", (0.0, 0.40, -0.02), (0.56, 0.11, 0.68), bevel=0.06)
    b.add_transformed_box("chassis", "dark_gunmetal",  (0.0, 0.48,  0.14), (0.34, 0.06, 0.50), bevel=0.03)
    b.add_transformed_box("chassis", "titanium_armor", (0.0, 0.46, -0.44), (0.32, 0.05, 0.22), bevel=0.03)
    b.add_transformed_box("chassis", "dark_gunmetal",  (0.0,-0.33,  0.04), (0.62, 0.09, 0.74), bevel=0.05)
    b.add_bolts_row("chassis", "dark_gunmetal", (-0.42, 0.515, -0.52), (-0.42, 0.515, 0.52), 7)
    b.add_bolts_row("chassis", "dark_gunmetal", ( 0.42, 0.515, -0.52), ( 0.42, 0.515, 0.52), 7)

    # Large recessed cyan central front core + heavy bolted guard collar CLEAR OF st_heavy (z = -0.96..-1.16)
    b.add_cylinder("chassis", "dark_gunmetal",   (0.0, -0.02, -0.98), 0.30, 0.32, 0.24, slices=24, rot=(math.pi * 0.5, 0, 0))
    b.add_torus("chassis", "titanium_armor",     (0.0, -0.02, -1.10), 0.28, 0.058, 24, 10, rot=(math.pi * 0.5, 0, 0))
    b.add_cylinder("core_glow", "emissive_team", (0.0, -0.02, -1.07), 0.22, 0.22, 0.08, slices=24, rot=(math.pi * 0.5, 0, 0))

    # Twin angled lower cyan chin vents + heavy rear propulsion block
    b.add_transformed_box("core_glow", "emissive_team", (0.0, 0.08, 1.18), (0.32, 0.07, 0.04))
    for side in (-1.0, 1.0):
        # Flush sloped hazard chevron shoulder armor plate (zero sticking-out ear tabs)
        b.add_transformed_box("chassis", "hazard_stripes", (side * 0.62, 0.29, -0.18), (0.14, 0.015, 0.36),
                              rot=(0.0, 0.0, -side * 0.52), bevel=0.008)

        # Twin angled lower 3-bar cyan chin vents
        b.add_transformed_box("chassis", "dark_gunmetal", (side * 0.40, -0.20, -0.94), (0.14, 0.085, 0.12), rot=(0, -side * 0.28, 0), bevel=0.02)
        for bar in (-0.032, 0.0, 0.032):
            b.add_transformed_box("core_glow", "emissive_team", (side * 0.41, -0.20 + bar, -1.00), (0.09, 0.012, 0.03),
                                  rot=(0, -side * 0.28, 0))

        # Heavy twin mechanical connecting girder arms
        b.add_transformed_box("chassis", "dark_gunmetal", (side * 0.94, 0.02, 0.02), (0.28, 0.15, 0.36), bevel=0.03)
        b.add_cylinder("chassis", "titanium_armor", (side * 0.88, 0.02, -0.24), 0.09, 0.09, 0.32, slices=12, rot=(0, 0, math.pi * 0.5))
        b.add_cylinder("chassis", "titanium_armor", (side * 0.88, 0.02,  0.26), 0.09, 0.09, 0.32, slices=12, rot=(0, 0, math.pi * 0.5))

        # Massive thick armored side propulsion pods (faceted heavy housing + upper turbine shroud)
        px, py, pz = side * 1.38, -0.02, 0.04
        b.add_transformed_box("chassis", "titanium_armor", (px, py, pz), (0.34, 0.28, 0.62), bevel=0.09)
        b.add_transformed_box("chassis", "dark_gunmetal",  (px, py + 0.16, pz), (0.28, 0.14, 0.50), bevel=0.05)
        b.add_hollow_ring("chassis", "titanium_armor", (px, py + 0.31, pz), 0.19, 0.27, 0.06, segments=20)
        b.add_transformed_box("chassis", "hazard_stripes", (px, py + 0.305, pz - 0.34), (0.22, 0.016, 0.14), bevel=0.008)

        # Violet secondary energy accents (3-bar illuminated grilles front & side + violet rear turbine ring!)
        for bar in (-0.065, 0.0, 0.065):
            b.add_transformed_box("core_glow", "emissive_violet", (px, py - 0.02 + bar, pz - 0.62), (0.18, 0.020, 0.03))
            b.add_transformed_box("core_glow", "emissive_violet", (px + side * 0.34, py - 0.02 + bar, pz), (0.03, 0.020, 0.24))
        b.add_torus("core_glow", "emissive_violet", (px, py, pz + 0.61), 0.20, 0.042, 20, 10, rot=(math.pi * 0.5, 0, 0))
        b.add_cylinder("core_glow", "emissive_violet", (px, py, pz + 0.66), 0.15, 0.05, 0.20, slices=16, rot=(math.pi * 0.5, 0, 0))

        # Twin heavy rear hull thrusters
        b.add_transformed_box("chassis", "dark_gunmetal", (side * 0.44, -0.06, 1.12), (0.18, 0.16, 0.24), bevel=0.04)
        b.add_cylinder("core_glow", "emissive_team", (side * 0.44, -0.06, 1.24), 0.13, 0.04, 0.22, slices=16, rot=(math.pi * 0.5, 0, 0))

        # Heavy twin underslung emitter cannons
        b.add_cylinder("chassis", "dark_gunmetal", (side * 0.56, -0.24, -0.94), 0.08, 0.07, 0.54, slices=12, rot=(math.pi * 0.5, 0, 0))

        # Rotor embedded inside top turbine intake ring
        r_grp = "rotor_left" if side < 0 else "rotor_right"
        b.add_cylinder(r_grp, "dark_gunmetal", (0.0, 0.0, 0.0), 0.065, 0.065, 0.06, slices=12)
        for k in range(5):
            ang = k * (2.0 * math.pi / 5.0)
            b.add_transformed_box(r_grp, "titanium_armor", (math.cos(ang) * 0.12, 0.0, math.sin(ang) * 0.12),
                                  (0.095, 0.012, 0.040), rot=(0.25, -ang, 0.0))

    b.write_obj(os.path.join(DRONE_DIR, "titan.obj"))


# ============================================================================
# 4. ENVIRONMENT ASSETS (Neon Foundry - Ref Sheets 02 & 08)
# ============================================================================
def build_environment_assets():
    # A. Central Reactor Tower (layered base, 4 buttress arches, glass, core, rings)
    r = ObjBuilder("CentralReactor")
    # 2-tier octagonal layered industrial base (radius <= 3.4m to match gameplay cylinder)
    r.add_cylinder("reactor_static", "dark_gunmetal",   (0, 0.50, 0), 3.40, 3.15, 1.00, slices=16)
    r.add_cylinder("reactor_static", "titanium_armor",  (0, 1.45, 0), 3.05, 2.75, 0.90, slices=16)
    r.add_cylinder("reactor_static", "dark_gunmetal",   (0, 2.15, 0), 2.55, 2.40, 0.50, slices=16)
    # Perimeter cyan base light strip & hazard ring
    r.add_torus("reactor_static", "emissive_cyan", (0, 1.02, 0), 3.16, 0.08, 32, 8)
    r.add_torus("reactor_static", "emissive_amber", (0, 1.92, 0), 2.68, 0.06, 24, 8)

    # Top containment collar & machinery crown (y = 9.8..12.4m)
    r.add_cylinder("reactor_static", "dark_gunmetal",  (0, 10.35, 0), 2.70, 2.95, 1.10, slices=16)
    r.add_cylinder("reactor_static", "titanium_armor", (0, 11.55, 0), 3.10, 3.30, 1.30, slices=16)
    r.add_torus("reactor_static", "emissive_cyan", (0, 9.85, 0), 2.78, 0.09, 32, 8)

    # 4 heavy sweeping metallic support columns / buttresses
    for i in range(4):
        ang = i * (math.pi * 0.5) + math.pi * 0.25
        cx, cz = math.cos(ang) * 2.82, math.sin(ang) * 2.82
        r.add_transformed_box("reactor_static", "titanium_armor", (cx, 6.0, cz), (0.34, 5.2, 0.42), rot=(0, -ang, 0), bevel=0.05)
        r.add_transformed_box("reactor_static", "warning_orange", (cx * 0.96, 3.2, cz * 0.96), (0.18, 0.65, 0.14), rot=(0, -ang, 0))
        r.add_transformed_box("reactor_static", "emissive_amber", (cx * 1.04, 8.2, cz * 1.04), (0.06, 0.45, 0.08), rot=(0, -ang, 0))

    # Inner glowing cyan-violet vertical energy column
    r.add_cylinder("reactor_core", "emissive_violet", (0, 6.0, 0), 1.05, 1.05, 8.2, slices=24, capped=False)
    r.add_cylinder("reactor_core", "emissive_cyan",   (0, 6.0, 0), 0.56, 0.56, 8.4, slices=20, capped=False)

    # Transparent containment glass cylinder
    r.add_cylinder("reactor_glass", "glass", (0, 6.0, 0), 2.08, 2.08, 7.6, slices=32, capped=False)

    # Animated concentric ring (exported as its own clean part)
    ring = ObjBuilder("ReactorRing")
    ring.add_hollow_ring("ring", "dark_gunmetal", (0, 0, 0), 2.35, 3.35, 0.34, segments=32)
    for k in range(6):
        a = k * (math.pi / 3.0)
        ring.add_hollow_ring("ring", "emissive_cyan", (0, -0.18, 0), 2.65, 3.38, 0.10, segments=24, arc_start=a + 0.08, arc_span=0.72)
        ring.add_transformed_box("ring", "titanium_armor", (math.cos(a) * 3.05, 0.0, math.sin(a) * 3.05),
                                 (0.32, 0.24, 0.22), rot=(0, -a, 0), bevel=0.03)
    r.write_obj(os.path.join(ENV_DIR, "central_reactor.obj"))
    ring.write_obj(os.path.join(ENV_DIR, "reactor_ring.obj"))

    # B. Reinforced Storage Crate (unit scaled to match Arena boxes)
    cr = ObjBuilder("CrateHeavy")
    cr.add_transformed_box("crate", "dark_gunmetal", (0, 0, 0), (0.48, 0.48, 0.48), bevel=0.04)
    cr.add_transformed_box("crate", "titanium_armor", (0, 0.44, 0), (0.50, 0.06, 0.50), bevel=0.02)
    cr.add_transformed_box("crate", "titanium_armor", (0,-0.44, 0), (0.50, 0.06, 0.50), bevel=0.02)
    cr.add_transformed_box("crate", "emissive_cyan",  (0, 0.18, 0.49), (0.28, 0.03, 0.02))
    cr.add_transformed_box("crate", "emissive_cyan",  (0, 0.18,-0.49), (0.28, 0.03, 0.02))
    cr.add_transformed_box("crate", "warning_orange", (0.49, 0.0, 0.0), (0.02, 0.12, 0.26))
    cr.add_transformed_box("crate", "warning_orange", (-0.49,0.0, 0.0), (0.02, 0.12, 0.26))
    cr.write_obj(os.path.join(ENV_DIR, "crate_heavy.obj"))

    # C. Concrete & Hazard Cover Barrier
    bar = ObjBuilder("BarrierHazard")
    bar.add_transformed_box("barrier", "industrial_concrete", (0, -0.05, 0), (0.50, 0.44, 0.50), bevel=0.08)
    bar.add_transformed_box("barrier", "hazard_stripes", (0, -0.36, 0), (0.51, 0.12, 0.51), bevel=0.02)
    bar.add_transformed_box("barrier", "titanium_armor", (0, 0.41, 0), (0.44, 0.08, 0.44), bevel=0.03)
    bar.add_transformed_box("barrier", "emissive_amber", (0, 0.36, 0.47), (0.34, 0.025, 0.02))
    bar.add_transformed_box("barrier", "emissive_amber", (0, 0.36,-0.47), (0.34, 0.025, 0.02))
    bar.write_obj(os.path.join(ENV_DIR, "barrier_hazard.obj"))

    # D. Wall Exhaust Fan Housing & Blades
    fan_h = ObjBuilder("WallFanHousing")
    fan_h.add_hollow_ring("housing", "dark_gunmetal", (0, 0, 0), 2.15, 2.70, 0.65, segments=28, rot=(math.pi * 0.5, 0, 0))
    fan_h.add_cylinder("housing", "dark_gunmetal", (0, 0, -0.30), 2.25, 2.25, 0.12, slices=28, rot=(math.pi * 0.5, 0, 0))
    fan_h.add_torus("housing", "emissive_amber", (0, 0, 0.32), 2.45, 0.045, 28, 8, rot=(math.pi * 0.5, 0, 0))
    fan_h.write_obj(os.path.join(ENV_DIR, "wall_fan_housing.obj"))

    fan_b = ObjBuilder("WallFanBlades")
    fan_b.add_cylinder("blades", "titanium_armor", (0, 0, 0), 0.55, 0.45, 0.40, slices=16, rot=(math.pi * 0.5, 0, 0))
    for k in range(8):
        ang = k * (2.0 * math.pi / 8.0)
        fan_b.add_transformed_box("blades", "painted_steel", (math.cos(ang) * 1.28, math.sin(ang) * 1.28, 0.0),
                                  (0.82, 0.24, 0.03), rot=(0.45, 0.0, ang), bevel=0.01)
    fan_b.write_obj(os.path.join(ENV_DIR, "wall_fan_blades.obj"))

    # E. Portal Archway (Team Base Entrance)
    pg = ObjBuilder("PortalGate")
    pg.add_transformed_box("gate", "dark_gunmetal", (-3.8, 3.2, 0.0), (0.65, 3.2, 0.85), bevel=0.08)
    pg.add_transformed_box("gate", "dark_gunmetal", ( 3.8, 3.2, 0.0), (0.65, 3.2, 0.85), bevel=0.08)
    pg.add_transformed_box("gate", "titanium_armor", ( 0.0, 6.2, 0.0), (4.45, 0.70, 0.90), bevel=0.10)
    pg.add_transformed_box("gate", "emissive_team", (-3.1, 3.0, 0.48), (0.10, 2.8, 0.06))
    pg.add_transformed_box("gate", "emissive_team", ( 3.1, 3.0, 0.48), (0.10, 2.8, 0.06))
    pg.add_transformed_box("gate", "emissive_team", ( 0.0, 5.45, 0.48), (3.1, 0.12, 0.06))
    pg.write_obj(os.path.join(ENV_DIR, "portal_gate.obj"))

    # F. Catwalk Stairs & Safety Railings (rises 4.0m over 6.0m run along +X)
    st = ObjBuilder("CatwalkStairs")
    st.add_transformed_box("stairs", "painted_steel", (0.0, 1.9, -1.65), (3.8, 0.18, 0.12), rot=(0, 0, 0.58))
    st.add_transformed_box("stairs", "painted_steel", (0.0, 1.9,  1.65), (3.8, 0.18, 0.12), rot=(0, 0, 0.58))
    steps = 12
    for i in range(steps):
        t = (i + 0.5) / steps
        sx = -3.0 + t * 6.0
        sy = t * 3.85
        st.add_transformed_box("stairs", "floor_grating", (sx, sy, 0.0), (0.28, 0.06, 1.55))
    # Orange safety handrails
    st.add_transformed_box("stairs", "warning_orange", (0.0, 2.95, -1.62), (3.85, 0.05, 0.05), rot=(0, 0, 0.58))
    st.add_transformed_box("stairs", "warning_orange", (0.0, 2.95,  1.62), (3.85, 0.05, 0.05), rot=(0, 0, 0.58))
    for px in (-2.6, 0.0, 2.6):
        py = (px + 3.0) / 6.0 * 3.85 + 0.55
        st.add_transformed_box("stairs", "warning_orange", (px, py, -1.62), (0.04, 0.55, 0.04))
        st.add_transformed_box("stairs", "warning_orange", (px, py,  1.62), (0.04, 0.55, 0.04))
    st.write_obj(os.path.join(ENV_DIR, "catwalk_stairs.obj"))

    # G. Hanging Team Banner (exact UV 0..1 on cloth front/back)
    bn = ObjBuilder("TeamBanner")
    bn.add_transformed_box("frame", "dark_gunmetal", (0.0, 2.05, 0.0), (1.35, 0.10, 0.10), bevel=0.02)
    bn.add_quad("cloth", "team_banner", (-1.15, -1.9, 0.02), (1.15, -1.9, 0.02), (1.15, 1.9, 0.02), (-1.15, 1.9, 0.02),
                (0,0,1), (0,0,1), (0,0,1), (0,0,1), (0,1), (1,1), (1,0), (0,0))
    bn.add_quad("cloth", "team_banner", (1.15, -1.9, -0.02), (-1.15, -1.9, -0.02), (-1.15, 1.9, -0.02), (1.15, 1.9, -0.02),
                (0,0,-1), (0,0,-1), (0,0,-1), (0,0,-1), (0,1), (1,1), (1,0), (0,0))
    bn.write_obj(os.path.join(ENV_DIR, "banner.obj"))

    # H. Energy Recharge Station Pad
    rs = ObjBuilder("RechargeStation")
    rs.add_cylinder("pad", "dark_gunmetal", (0, 0.10, 0), 2.8, 2.4, 0.20, slices=16)
    rs.add_hollow_ring("pad", "titanium_armor", (0, 0.22, 0), 1.65, 2.35, 0.10, segments=24)
    rs.add_hollow_ring("pad", "emissive_green", (0, 0.25, 0), 1.35, 1.62, 0.08, segments=24)
    for k in range(4):
        a = k * (math.pi * 0.5)
        rs.add_transformed_box("pad", "emissive_green", (math.cos(a) * 0.9, 0.22, math.sin(a) * 0.9),
                               (0.55, 0.04, 0.10), rot=(0, -a, 0))
    rs.write_obj(os.path.join(ENV_DIR, "recharge_station.obj"))


def main():
    os.makedirs(DRONE_DIR, exist_ok=True)
    os.makedirs(ENV_DIR, exist_ok=True)
    print("Generating hard-surface 3D OBJ models...")
    build_phantom()
    build_vanguard()
    build_titan()
    build_environment_assets()
    print("Done generating 3D models.")


if __name__ == "__main__":
    main()
