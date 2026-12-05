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

static std::string PathToFileUrl(const fs::path& p) {
    std::string raw = fs::weakly_canonical(p).string();
    std::string encoded = "file://";
    for (unsigned char c : raw) {
        if (c == ' ') encoded += "%20";
        else if (c == '#') encoded += "%23";
        else if (c == '?') encoded += "%3F";
        else encoded += static_cast<char>(c);
    }
    return encoded;
}

int main(int argc, char* argv[]) {
    char exePath[PATH_MAX];
    ssize_t len = readlink("/proc/self/exe", exePath, sizeof(exePath) - 1);
    if (len == -1) { perror("readlink"); return 1; }
    exePath[len] = '\0';

    char* lastSlash = strrchr(exePath, '/');
    if (lastSlash) *lastSlash = '\0';

    AppConfig cfg;
    std::string entryUrl;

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
            entryUrl = PathToFileUrl(indexPath);
        } else {
            entryUrl = PathToFileUrl(projectPath);
        }
    } else {
        entryUrl = "chrome://muonic/content/welcome.html";
    }

    setenv("MUONIC_ENTRY_URL", entryUrl.c_str(), 1);
    setenv("MUONIC_WIN_TITLE", cfg.name.c_str(), 1);
    setenv("MUONIC_WIN_WIDTH", std::to_string(cfg.width).c_str(), 1);
    setenv("MUONIC_WIN_HEIGHT", std::to_string(cfg.height).c_str(), 1);
    setenv("MUONIC_WIN_FRAME", cfg.frame ? "1" : "0", 1);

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
    std::cout << "[MuonicJS] Loading: " << entryUrl
              << " [" << cfg.name << " - " << cfg.width << "x" << cfg.height << "]" << std::endl;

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

