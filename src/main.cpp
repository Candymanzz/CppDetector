// CppDetector: reference-based frame inspection with a web test UI.
// Usage: cppdetector [--frames DIR] [--port N] [--web DIR] [--opencv-threads 1..8] [--bench [--dataset-only] [--verbose]]
// Numerical report: --report FILE.jsonl [--camera 0..9] [--limit N] [--defect] [--data DIR]
#include "app/app.h"
#include "app/bench.h"
#include "app/report.h"
#include "web/routes.h"
#include <iostream>
#include <string>

#ifndef CD_SOURCE_DIR
#define CD_SOURCE_DIR "."
#endif

int main(int argc, char** argv) {
    cv::setNumThreads(1); // direct CLI default; the UI launcher explicitly selects four
    namespace fs = std::filesystem;
    fs::path frames = fs::path(CD_SOURCE_DIR) / "frames36";
    fs::path webDir = fs::path(CD_SOURCE_DIR) / "web";
    fs::path data = fs::path(CD_SOURCE_DIR);
    int port = 8080, opencvThreads = 1;
    bool bench = false;
    fs::path report;
    int reportCamera=-1, reportLimit=0;
    bool reportDefect=false;
    for (int i = 1; i < argc; ++i) {
        std::string k = argv[i];
        if (k == "--bench") bench = true;
        else if (i + 1 < argc && k == "--opencv-threads") opencvThreads = std::stoi(argv[++i]);
        else if (i + 1 < argc && k == "--report") report = argv[++i];
        else if (i + 1 < argc && k == "--camera") reportCamera = std::stoi(argv[++i]);
        else if (i + 1 < argc && k == "--limit") reportLimit = std::stoi(argv[++i]);
        else if (k == "--defect") reportDefect=true;
        else if (i + 1 < argc && k == "--frames") frames = argv[++i];
        else if (i + 1 < argc && k == "--port") port = std::stoi(argv[++i]);
        else if (i + 1 < argc && k == "--data") data = argv[++i];
        else if (i + 1 < argc && k == "--web") webDir = argv[++i];
    }
    if(opencvThreads<1||opencvThreads>8){std::cerr<<"--opencv-threads must be 1..8\n";return 1;}
    cv::setNumThreads(opencvThreads);
    if (bench) return cd::runBench(frames, std::vector<std::string>(argv + 1, argv + argc));
    if (reportCamera < -1 || reportCamera >= cd::kCameras || reportLimit < 0) {
        std::cerr << "--camera must be 0..9; --limit must be >= 0\n";return 1;
    }

    // settings are kept per dataset (folder name), so different frame sets do not overwrite each other
    const auto stem = "config_" + frames.filename().string();
    auto legacy = data / "config" / (stem + "_position-x-y.json");
    if (!fs::exists(legacy)) legacy = data / "config" / (stem + ".json");
    cd::App app(frames, data / "config" / (stem + "_52aa31ea.json"),
                report.empty() ? data / "logs" / "52aa31ea" : fs::path(report.string()+".logs"),
                legacy);
    if (!report.empty()) {
        try { return cd::runReport(app,report,reportCamera,reportLimit,reportDefect); }
        catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
    }

    httplib::Server svr;
    svr.new_task_queue = [] { return new httplib::ThreadPool(8); };
    svr.set_payload_max_length(64 * 1024 * 1024);
    cd::registerRoutes(svr, app);
    if (!svr.set_mount_point("/", webDir.string())) {
        std::cerr << "web dir not found: " << webDir << "\n";
        return 1;
    }
    std::cout << "frames: " << frames << "\nUI: http://localhost:" << port << "/\n" << std::flush;
    if (!svr.listen("127.0.0.1", port)) {
        std::cerr << "cannot listen on port " << port << "\n";
        return 1;
    }
}
