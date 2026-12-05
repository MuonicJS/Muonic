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

    // 1. Construir rutas al directorio, al binario de Gecko y a application.ini
    char geckoDir[PATH_MAX];
    char geckoBin[PATH_MAX];
    char appIni[PATH_MAX];

    // Intentar con rutas relativas al ejecutable (build/../)
    snprintf(geckoDir, sizeof(geckoDir), "%s/../vendor/gecko/bin", exePath);
    snprintf(geckoBin, sizeof(geckoBin), "%s/firefox", geckoDir);
    snprintf(appIni, sizeof(appIni), "%s/../app/application.ini", exePath);

    // Fallback por si se ejecuta desde la raíz del proyecto
    if (access(geckoBin, X_OK) == -1) {
        snprintf(geckoDir, sizeof(geckoDir), "./vendor/gecko/bin");
        snprintf(geckoBin, sizeof(geckoBin), "%s/firefox", geckoDir);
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
        // 🌟 SOLUCIÓN DE JUAN: Configurar LD_LIBRARY_PATH SOLO para el hijo
        setenv("LD_LIBRARY_PATH", geckoDir, 1);

        // Lanzar Gecko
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
