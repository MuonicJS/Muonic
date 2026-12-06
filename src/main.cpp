#include <unistd.h>
#include <sys/wait.h>
#include <sys/stat.h>
#include <limits.h>
#include <string.h>
#include <stdio.h>
#include <stdlib.h>
#include <errno.h>
#include <signal.h>
#include <pwd.h>
#include <iostream>
#include <fstream>
#include <sstream>
#include <filesystem>
#include <regex>

#include "ipc.hpp"

namespace fs = std::filesystem;

struct AppConfig {
    std::string name = "Muonic.js";
    int width = 1024;
    int height = 768;
    bool frame = true;
    std::string entry = "index.html";
    std::string icon = "";
};

static AppConfig ParseMuonicJson(const fs::path& jsonPath) {
    AppConfig cfg;
    std::ifstream file(jsonPath);
    if (!file.is_open()) return cfg;
    std::stringstream buffer;
    buffer << file.rdbuf();
    std::string content = buffer.str();
    std::smatch match;
    if (std::regex_search(content, match, std::regex(R"raw("name"\s*:\s*"([^"]+)")raw"))) cfg.name = match[1].str();
    if (std::regex_search(content, match, std::regex(R"raw("entry"\s*:\s*"([^"]+)")raw"))) cfg.entry = match[1].str();
    if (std::regex_search(content, match, std::regex(R"raw("width"\s*:\s*(\d+))raw"))) cfg.width = std::stoi(match[1].str());
    if (std::regex_search(content, match, std::regex(R"raw("height"\s*:\s*(\d+))raw"))) cfg.height = std::stoi(match[1].str());
    if (std::regex_search(content, match, std::regex(R"raw("frame"\s*:\s*(true|false))raw"))) cfg.frame = (match[1].str() == "true");
    if (std::regex_search(content, match, std::regex(R"raw("icon"\s*:\s*"([^"]+)")raw"))) cfg.icon = match[1].str();
    return cfg;
}

/* El perfil se reutiliza para conservar localStorage, pero sus preferencias
 * se reescriben en cada arranque: un perfil cacheado podía mantener valores
 * de una ejecución anterior y romper la ventana. También se descarta el lock
 * de una instancia que ya no existe (típico tras un cierre forzado). */
static void PrepareProfile(const fs::path& profileDir, const fs::path& shellAppDir,
                           bool frameless) {
    std::error_code ec;
    fs::create_directories(profileDir, ec);

    const fs::path lockPath = profileDir / "lock";
    if (fs::is_symlink(lockPath, ec)) {
        const std::string target = fs::read_symlink(lockPath, ec).string();
        const size_t sep = target.rfind(":+");
        bool stale = true;
        if (sep != std::string::npos) {
            const pid_t owner = static_cast<pid_t>(strtol(target.c_str() + sep + 2, nullptr, 10));
            if (owner > 0 && kill(owner, 0) == 0) stale = false;
        }
        if (stale) fs::remove(lockPath, ec);
    }

    const fs::path prefsPath = shellAppDir / "defaults" / "preferences" / "prefs.js";
    std::ifstream defaults(prefsPath);
    std::ofstream userJs(profileDir / "user.js", std::ios::trunc);
    if (!userJs.is_open()) return;

    userJs << "// Generado por Muonic.js; no editar a mano.\n";
    if (!defaults.is_open()) return;

    static const std::regex prefRe(R"raw(^\s*pref\(\s*"([^"]+)"\s*,\s*(.*?)\s*\);\s*$)raw");
    std::string line;
    std::smatch match;
    while (std::getline(defaults, line)) {
        if (std::regex_match(line, match, prefRe)) {
            if (frameless && match[1].str() == "toolkit.defaultChromeURI") continue;
            userJs << "user_pref(\"" << match[1].str() << "\", " << match[2].str() << ");\n";
        }
    }

    /* La ventana inicial se crea antes de que corra cualquier script: para
     * quitar los bordes hay que abrir la ventana real desde bootstrap.xhtml
     * con titlebar=no en lugar de hacerlo directamente. */
    if (frameless) {
        userJs << "user_pref(\"toolkit.defaultChromeURI\", "
                  "\"chrome://muonic/content/bootstrap.xhtml\");\n";
    }
}

/* Icono definido por la app (relativo a su directorio) o el incluido en el
 * shell. Siempre devolvemos una ruta absoluta: el archivo .desktop y Gecko
 * necesitan una ruta que no dependa del cwd. */
static fs::path ResolveIcon(const std::string& icon,
                            const fs::path& appDir,
                            const fs::path& shellAppDir) {
    if (!icon.empty() && !appDir.empty()) {
        const fs::path candidate = fs::path(appDir) / icon;
        if (fs::exists(candidate)) return fs::weakly_canonical(candidate);
    }
    return fs::weakly_canonical(shellAppDir / "chrome" / "icons" / "default" /
                                "muonic-window.png");
}

/* KDE Plasma / Wayland identifican la ventana por el archivo .desktop: sin
 * Icon= y StartupWMClass= la barra de tareas muestra el icono genérico. */
static void WriteDesktopFile(const fs::path& iconPath, const std::string& executable) {
#ifdef __linux__
    const char* home = getenv("HOME");
    if (!home || !*home) {
        if (const passwd* pw = getpwuid(getuid())) home = pw->pw_dir;
    }
    if (!home || !*home) return;

    std::error_code ec;
    const fs::path appsDir = fs::path(home) / ".local" / "share" / "applications";
    fs::create_directories(appsDir, ec);
    if (ec) return;

    std::ofstream desktop(appsDir / "muonicjs.desktop", std::ios::trunc);
    if (!desktop.is_open()) return;

    desktop << "[Desktop Entry]\n"
            << "Type=Application\n"
            << "Name=Muonic.js\n"
            << "Exec=" << executable << " %u\n"
            << "Icon=" << iconPath.string() << "\n"
            << "NoDisplay=true\n"
            << "StartupWMClass=muonicjs\n"
            << "Terminal=false\n";
#endif
}

int main(int argc, char* argv[]) {
    char exePath[PATH_MAX];
    ssize_t len = readlink("/proc/self/exe", exePath, sizeof(exePath) - 1);
    if (len == -1) { perror("readlink"); return 1; }
    exePath[len] = '\0';
    char* lastSlash = strrchr(exePath, '/');
    if (lastSlash) *lastSlash = '\0';

    AppConfig cfg;
    std::string appDir = "";
    std::string entryFile = "";

    if (argc > 1) {
        fs::path projectPath(argv[1]);
        if (!fs::exists(projectPath)) {
            std::cerr << "Error: Path " << projectPath << " does not exist." << std::endl;
            return 1;
        }
        if (fs::is_directory(projectPath)) {
            fs::path jsonPath = projectPath / "muonic.json";
            if (fs::exists(jsonPath)) cfg = ParseMuonicJson(jsonPath);

            fs::path indexPath = projectPath / cfg.entry;
            if (!fs::exists(indexPath)) {
                std::cerr << "Error: Entry file '" << cfg.entry << "' not found." << std::endl;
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

    // 🔥 Pasamos las rutas separadas, NO la URL completa
    setenv("MUONIC_APP_DIR", appDir.c_str(), 1);
    setenv("MUONIC_ENTRY_FILE", entryFile.c_str(), 1);
    setenv("MUONIC_WIN_TITLE", cfg.name.c_str(), 1);

    std::string sWidth = std::to_string(cfg.width);
    std::string sHeight = std::to_string(cfg.height);
    setenv("MUONIC_WIN_WIDTH", sWidth.c_str(), 1);
    setenv("MUONIC_WIN_HEIGHT", sHeight.c_str(), 1);
    setenv("MUONIC_WIN_FRAME", cfg.frame ? "true" : "false", 1);

    std::string fullBinPath = std::string(exePath) + "/muonic";
    setenv("MUONIC_BIN_PATH", fullBinPath.c_str(), 1);

    char geckoDir[PATH_MAX], geckoBin[PATH_MAX], appIni[PATH_MAX];
    snprintf(geckoDir, sizeof(geckoDir), "%s/../vendor/gecko/bin", exePath);
    snprintf(geckoBin, sizeof(geckoBin), "%s/firefox", geckoDir);
    snprintf(appIni, sizeof(appIni), "%s/../app/application.ini", exePath);

    if (access(geckoBin, X_OK) == -1) {
        snprintf(geckoDir, sizeof(geckoDir), "./vendor/gecko/bin");
        snprintf(geckoBin, sizeof(geckoBin), "%s/firefox", geckoDir);
        snprintf(appIni, sizeof(appIni), "./app/application.ini");
    }

    const char* profile = "/tmp/muonic-profile";
    const fs::path shellAppDir = fs::path(appIni).parent_path();
    const fs::path iconPath = ResolveIcon(cfg.icon, appDir, shellAppDir);
    setenv("MUONIC_WIN_ICON", iconPath.string().c_str(), 1);
    WriteDesktopFile(iconPath, fullBinPath);
    PrepareProfile(profile, shellAppDir, !cfg.frame);

    std::cout << "[MuonicJS] Main Process started." << std::endl;
    std::cout << "[MuonicJS] Icon: " << iconPath.string() << std::endl;
    if (!appDir.empty()) {
        std::cout << "[MuonicJS] Loading: " << appDir << "/" << entryFile << std::endl;
    } else {
        std::cout << "[MuonicJS] Loading welcome screen..." << std::endl;
    }

    /* Puente IPC: el servidor arranca antes del fork para que el proceso
     * Gecko herede MUONIC_IPC_SOCKET y pueda conectarse de inmediato. */
    const pid_t mainPid = getpid();
    IpcServer ipc("/tmp/muonic-ipc-" + std::to_string(mainPid) + ".sock");

    ipc.setHandler("ping", [](const std::string&) {
        return std::string("pong from Muonic C++ Main Process");
    });

    ipc.setHandler("sys:info", [mainPid](const std::string&) {
        char host[256] = "unknown";
        if (::gethostname(host, sizeof(host)) != 0) {
            std::strncpy(host, "unknown", sizeof(host));
        }
        host[sizeof(host) - 1] = '\0';
        return std::string("{\"os\":\"linux\",\"arch\":\"x86_64\",\"hostname\":\"") +
               IpcServer::escape(host) + "\",\"mainPid\":" +
               std::to_string(mainPid) + "}";
    });

    ipc.setHandler("app:version", [](const std::string&) {
        return std::string("0.1.0");
    });

    ipc.start();
    setenv("MUONIC_IPC_SOCKET", ipc.path().c_str(), 1);

    pid_t pid = fork();
    if (pid == 0) {
        setenv("LD_LIBRARY_PATH", geckoDir, 1);
        if (getenv("MUONIC_DEBUG")) {
            execl(geckoBin, geckoBin, "-app", appIni, "-profile", profile,
                  "-no-remote", "-jsconsole", (char*)NULL);
        } else {
            execl(geckoBin, geckoBin, "-app", appIni, "-profile", profile,
                  "-no-remote", (char*)NULL);
        }
        perror("execl");
        return 1;
    } else if (pid > 0) {
        int status;
        waitpid(pid, &status, 0);
        ipc.stop();
        return WEXITSTATUS(status);
    } else {
        perror("fork");
        return 1;
    }
}
