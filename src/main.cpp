#include "mozilla/Bootstrap.h"
#include <dlfcn.h>
#include <filesystem>
#include <iostream>
#include <string>

using namespace mozilla;

// Firma exacta de la función exportada por libxul.so
typedef nsresult (*GetBootstrapType)(Bootstrap::UniquePtr&);

int main(int argc, char* argv[]) {
    std::error_code ec;
    std::filesystem::path exeDir = std::filesystem::canonical("/proc/self/exe", ec).parent_path();
    
    // 1. Localizar libxul.so
    std::filesystem::path libxulPath = std::filesystem::weakly_canonical(exeDir / "../vendor/gecko/bin/libxul.so", ec);
    if (!std::filesystem::exists(libxulPath, ec)) {
        libxulPath = std::filesystem::weakly_canonical("./vendor/gecko/bin/libxul.so", ec);
    }

    // 2. Cargar libxul.so
    void* libxul = dlopen(libxulPath.c_str(), RTLD_NOW | RTLD_GLOBAL);
    if (!libxul) {
        std::cerr << "Error cargando libxul.so (" << libxulPath << "): " << dlerror() << std::endl;
        return 1;
    }

    // 3. Obtener el puntero a XRE_GetBootstrap
    auto getBootstrap = reinterpret_cast<GetBootstrapType>(dlsym(libxul, "XRE_GetBootstrap"));
    if (!getBootstrap) {
        std::cerr << "Error: No se encontró XRE_GetBootstrap: " << dlerror() << std::endl;
        dlclose(libxul);
        return 1;
    }

    Bootstrap::UniquePtr bootstrap;
    getBootstrap(bootstrap);
    if (!bootstrap) {
        std::cerr << "Error: XRE_GetBootstrap devolvió nullptr." << std::endl;
        dlclose(libxul);
        return 1;
    }

    // 4. Configurar las rutas de la aplicación
    std::filesystem::path appIniPath = std::filesystem::weakly_canonical(exeDir / "../app/application.ini", ec);
    if (!std::filesystem::exists(appIniPath, ec)) {
        appIniPath = std::filesystem::weakly_canonical("./app/application.ini", ec);
    }
    std::string appIniStr = appIniPath.string();
    std::string greHomeStr = libxulPath.parent_path().string();

    // 5. Inicializar BootstrapConfig (CRÍTICO: el tamaño debe ser exacto)
    BootstrapConfig config{};
    config.size = sizeof(config); 
    config.appini = appIniStr.c_str();
    config.greHome = greHomeStr.c_str();

    // 6. Arrancar Gecko
    bootstrap->NS_LogInit();
    
    // Si el usuario no pasa argumentos, le pasamos una URL por defecto
    if (argc == 1) {
        std::string defaultUrl = "https://example.com";
        char* newArgv[] = { argv[0], const_cast<char*>(defaultUrl.c_str()), nullptr };
        return bootstrap->XRE_main(2, newArgv, config);
    }

    int exitCode = bootstrap->XRE_main(argc, argv, config);
    bootstrap->NS_LogTerm();

    bootstrap.reset();
    dlclose(libxul);
    return exitCode;
}
