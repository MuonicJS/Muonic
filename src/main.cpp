#include <unistd.h>
#include <sys/wait.h>
#include <sys/stat.h>
#include <limits.h>
#include <string.h>
#include <stdio.h>
#include <stdlib.h>
#include <iostream>

int main(int argc, char* argv[]) {
    char exePath[PATH_MAX];
    ssize_t len = readlink("/proc/self/exe", exePath, sizeof(exePath) - 1);
    if (len == -1) {
        perror("readlink");
        return 1;
    }
    exePath[len] = '\0';

    char* lastSlash = strrchr(exePath, '/');
    if (lastSlash) *lastSlash = '\0';

    // 1. Construir rutas al binario de Gecko y a application.ini
    char geckoBin[PATH_MAX];
    char appIni[PATH_MAX];
    snprintf(geckoBin, sizeof(geckoBin), "%s/../vendor/gecko/bin/firefox", exePath);
    snprintf(appIni, sizeof(appIni), "%s/../app/application.ini", exePath);

    if (access(geckoBin, X_OK) == -1) {
        snprintf(geckoBin, sizeof(geckoBin), "./vendor/gecko/bin/firefox");
        snprintf(appIni, sizeof(appIni), "./app/application.ini");
    }

    if (access(geckoBin, X_OK) == -1) {
        std::cerr << "Error: No se encuentra el binario de Gecko en " << geckoBin << std::endl;
        return 1;
    }

    // 2. Asegurarse de que existe la carpeta del perfil temporal
    mkdir("/tmp/muonic-profile", 0700);

    std::cout << "[MuonicJS] Main Process iniciado." << std::endl;
    std::cout << "[MuonicJS] Lanzando Gecko Renderer..." << std::endl;

    // 3. Lanzar el subproceso
    pid_t pid = fork();
    if (pid == 0) {
        // Correcciones de Juan:
        // - argv[0] es la ruta completa al binario (para que encuentre omni.ja)
        // - -profile apunta a /tmp para no tocar el Firefox del sistema
        execl(geckoBin, geckoBin, "-app", appIni, "-profile", "/tmp/muonic-profile", "-no-remote", (char*)NULL);
        
        perror("execl");
        return 1;
    } else if (pid > 0) {
        int status;
        waitpid(pid, &status, 0);
        std::cout << "[MuonicJS] Renderer cerrado. Main Process terminando." << std::endl;
        return WEXITSTATUS(status);
    } else {
        perror("fork");
        return 1;
    }
}
