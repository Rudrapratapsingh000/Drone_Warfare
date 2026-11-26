#include "core/Application.hpp"
#include "core/Logger.hpp"

#include <string>

int main(int argc, char** argv) {
    dw::AppOptions opts;
    for (int i = 1; i < argc; ++i) {
        const std::string arg = argv[i];
        if (arg == "--bot-only") {
            opts.botOnlyMode = true;
        } else if (arg == "--smoke-test") {
            opts.smokeTest = true;
            if (opts.maxFrames == 0) opts.maxFrames = 10;
        } else if (arg == "--frames" && i + 1 < argc) {
            opts.maxFrames = std::stoi(argv[++i]);
        } else if (arg == "--capture" && i + 1 < argc) {
            opts.capturePath = argv[++i];
        } else if (arg == "--capture-models" && i + 1 < argc) {
            opts.captureModelsDir = argv[++i];
            opts.smokeTest = true;
            opts.maxFrames = 2;
        } else if (arg == "--state" && i + 1 < argc) {
            opts.startState = argv[++i];
        } else if (arg == "--debug") {
            opts.enableDebug = true;
        } else if (arg == "--no-vsync") {
            opts.disableVsync = true;
        }
    }

    dw::Application app;
    if (!app.Initialize(argc, argv, opts)) {
        DW_LOG_ERROR("Main", "Application initialization failed.");
        return 1;
    }
    return app.Run();
}
