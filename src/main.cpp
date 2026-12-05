#include <unistd.h>
#include <sys/wait.h>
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

    std::cout << "[MuonicJS] Main Process iniciado." << std::endl;
    std::cout << "[MuonicJS] Lanzando Gecko Renderer..." << std::endl;

    pid_t pid = fork();
    if (pid == 0) {
        execl(geckoBin, "firefox", "-app", appIni, "-no-remote", (char*)NULL);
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
