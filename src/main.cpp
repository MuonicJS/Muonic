#include <unistd.h>
#include <sys/wait.h>
#include <sys/stat.h>
#include <limits.h>
#include <string.h>
#include <stdio.h>
#include <stdlib.h>
#include <iostream>
#include <filesystem>

namespace fs = std::filesystem;

// Codificar espacios y caracteres especiales para que la URL no se rompa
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

    // 1. Determinar qué HTML cargar
    std::string entryUrl;
    if (argc > 1) {
        fs::path projectPath(argv[1]);
        if (!fs::exists(projectPath)) {
            std::cerr << "Error: La ruta " << projectPath << " no existe." << std::endl;
            return 1;
        }

        if (fs::is_directory(projectPath)) {
            fs::path indexPath = projectPath / "index.html";
            if (!fs::exists(indexPath)) {
                std::cerr << "Error: No se encontró index.html en " << projectPath << std::endl;
                return 1;
            }
            entryUrl = PathToFileUrl(indexPath);
        } else {
            entryUrl = PathToFileUrl(projectPath);
        }
    } else {
        // Sin argumentos: usar la ruta chrome interna de la plantilla
        entryUrl = "chrome://muonic/content/welcome.html";
    }

    // 2. Pasar la URL y la ruta del ejecutable al proceso de Gecko
    setenv("MUONIC_ENTRY_URL", entryUrl.c_str(), 1);
    std::string fullBinPath = std::string(exePath) + "/muonic";
    setenv("MUONIC_BIN_PATH", fullBinPath.c_str(), 1);

    // 3. Rutas de Gecko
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

    std::cout << "[MuonicJS] Main Process iniciado." << std::endl;
    std::cout << "[MuonicJS] Cargando: " << entryUrl << std::endl;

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
