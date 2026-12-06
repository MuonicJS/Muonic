    AppConfig cfg;
    std::string appDir;
    std::string entryFile = "index.html";

    if (argc > 1) {
        fs::path projectPath(argv[1]);
        if (!fs::exists(projectPath)) {
            std::cerr << "Error: The path " << projectPath << " does not exist." << std::endl;
            return 1;
        }

        if (fs::is_directory(projectPath)) {
            fs::path jsonPath = projectPath / "muonic.json";
            if (fs::exists(jsonPath)) {
                cfg = ParseMuonicJson(jsonPath);
            }

            fs::path indexPath = projectPath / cfg.entry;
            if (!fs::exists(indexPath)) {
                std::cerr << "Error: Entry file '" << cfg.entry << "' not found in " << projectPath << std::endl;
                return 1;
            }
            appDir = fs::weakly_canonical(projectPath).string();
            entryFile = cfg.entry;
        } else {
            fs::path canonicalFile = fs::weakly_canonical(projectPath);
            appDir = canonicalFile.parent_path().string();
            entryFile = canonicalFile.filename().string();
        }
    }

    setenv("MUONIC_APP_DIR", appDir.c_str(), 1);
    setenv("MUONIC_ENTRY_FILE", entryFile.c_str(), 1);
    setenv("MUONIC_WIN_TITLE", cfg.name.c_str(), 1);
    setenv("MUONIC_WIN_WIDTH", std::to_string(cfg.width).c_str(), 1);
    setenv("MUONIC_WIN_HEIGHT", std::to_string(cfg.height).c_str(), 1);
    setenv("MUONIC_WIN_FRAME", cfg.frame ? "1" : "0", 1);

    std::string fullBinPath = std::string(exePath) + "/muonic";
    setenv("MUONIC_BIN_PATH", fullBinPath.c_str(), 1);
