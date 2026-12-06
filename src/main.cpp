#include <unistd.h>
#include <sys/wait.h>
#include <sys/stat.h>
#include <limits.h>
#include <string.h>
#include <stdio.h>
#include <stdlib.h>
#include <iostream>
#include <fstream>
#include <sstream>
#include <filesystem>
#include <regex>

namespace fs = std::filesystem;

struct AppConfig {
    std::string name = "Muonic.js";
    int width = 1024;
    int height = 768;
    bool frame = true;
    std::string entry = "index.html";
};

static AppConfig ParseMuonicJson(const fs::path& jsonPath) {
    AppConfig cfg;
    std::ifstream file(jsonPath);
    if (!file.is_open()) return cfg;

    std::stringstream buffer;
    buffer << file.rdbuf();
    std::string content = buffer.str();

    std::smatch match;
    if (std::regex_search(content, match, std::regex(R"raw("name"\s*:\s*"([^"]+)")raw"))) {
        cfg.name = match[1].str();
    }
    if (std::regex_search(content, match, std::regex(R"raw("entry"\s*:\s*"([^"]+)")raw"))) {
        cfg.entry = match[1].str();
    }
    if (std::regex_search(content, match, std::regex(R"raw("width"\s*:\s*(\d+))raw"))) {
        cfg.width = std::stoi(match[1].str());
    }
    if (std::regex_search(content, match, std::regex(R"raw("height"\s*:\s*(\d+))raw"))) {
        cfg.height = std::stoi(match[1].str());
    }
    if (std::regex_search(content, match, std::regex(R"raw("frame"\s*:\s*(true|false))raw"))) {
        cfg.frame = (match[1].str() == "true");
    }

    return cfg;
}

int main(int argc, char* argv[]) {
    char exePath[PATH_MAX];
    ssize_t len = readlink("/proc/self/exe", exePath, sizeof(exePath) - 1);
    if (len == -1) { perror("readlink"); return 1; }
    exePath[len] = '\0';

    char* lastSlash = strrchr(exePath, '/');
    if (lastSlash) *lastSlash = '\0';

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

    // 🔥 CORRECCIÓN: Guardar los strings en variables para que setenv no lea basura
    std::string sWidth = std::to_string(cfg.width);
    std::string sHeight = std::to_string(cfg.height);
    std::string sFrame = cfg.frame ? "1" : "0";

    setenv("MUONIC_APP_DIR", appDir.c_str(), 1);
    setenv("MUONIC_ENTRY_FILE", entryFile.c_str(), 1);
    setenv("MUONIC_WIN_TITLE", cfg.name.c_str(), 1);
    setenv("MUONIC_WIN_WIDTH", sWidth.c_str(), 1);
    setenv("MUONIC_WIN_HEIGHT", sHeight.c_str(), 1);
    setenv("MUONIC_WIN_FRAME", sFrame.c_str(), 1);

    std::string fullBinPath = std::string(exePath) + "/muonic";
    setenv("MUONIC_BIN_PATH", fullBinPath.c_str(), 1);

    char geckoDir[PATH_MAX];
    char geckoBin[PATH_MAX];
    char appIni[PATH_MAX];
    snprintf(geckoDir, sizeof(geckoDir), "%s/../vendor/gecko/bin", exePath);
    snprintf(geckoBin, sizeof(geckoBin), "%s/firefox", geckoDir);
    snprintf(appIni, sizeof(appIni), "%s/../app/application.ini", exePath);

    if (access(geckoBin, X_OK) == -1) {
        snprintf(geckoDir, sizeof(geckoDir), "./vendor/gecko/bin");
        snprintf(geckoBin, sizeof(geckoBin), "%s/firefox", geckoDir);
        snprintf(appIni, sizeof(appIni), "./app/application.ini");
    }

    mkdir("/tmp/muonic-profile", 0700);

    std::cout << "[MuonicJS] Main Process started." << std::endl;
    if (appDir.empty()) {
        std::cout << "[MuonicJS] Loading welcome screen..." << std::endl;
    } else {
        std::cout << "[MuonicJS] Loading: " << appDir << "/" << entryFile
                  << " [" << cfg.name << " - " << cfg.width << "x" << cfg.height << "]" << std::endl;
    }

    pid_t pid = fork();
    if (pid == 0) {
        setenv("LD_LIBRARY_PATH", geckoDir, 1);
        execl(geckoBin, geckoBin, "-app", appIni, "-profile", "/tmp/muonic-profile", "-no-remote", (char*)NULL);
        perror("execl");
        return 1;
    } else if (pid > 0) {
        int status;
        waitpid(pid, &status, 0);
        return WEXITSTATUS(status);
    } else {
        perror("fork");
        return 1;
    }
}
