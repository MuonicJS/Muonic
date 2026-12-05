#include "nsXPCOM.h"
#include "nsXULAppAPI.h"
#include "nsIAppShellService.h"
#include "nsIAppWindow.h"
#include "nsIBaseWindow.h"
#include "nsIWebBrowserChrome.h"
#include "nsIAppShell.h"
#include "nsComponentManagerUtils.h"
#include "nsServiceManagerUtils.h"
#include "nsIFile.h"
#include "nsIURI.h"
#include "nsNetUtil.h"
#include "nsString.h"
#include <iostream>

int main(int argc, char *argv[]) {
    nsresult rv;

    // 1. Apuntar al directorio donde está libxul.so (TU RUTA LOCAL)
    // Asegúrate de ejecutar ./build/muonic desde la raíz del proyecto.
    nsCOMPtr<nsIFile> libxulDir;
    rv = NS_NewNativeLocalFile(nsCString("./vendor/gecko/bin"), getter_AddRefs(libxulDir));
    if (NS_FAILED(rv)) {
        std::cerr << "Error: Ruta de libxul inválida." << std::endl;
        return 1;
    }

    // 2. Inicializar el entorno completo de Gecko
    rv = XRE_InitEmbedding2(libxulDir, libxulDir, nullptr);
    if (NS_FAILED(rv)) {
        std::cerr << "Error: Falló XRE_InitEmbedding2 (rv = 0x"
                  << std::hex << static_cast<uint32_t>(rv) << ")" << std::endl;
        return 1;
    }

    // Las variables deben morir ANTES de TermEmbedding
    {
        nsCOMPtr<nsIAppShellService> appShellService =
            do_GetService("@mozilla.org/appshell/appShellService;1", &rv);
        if (NS_FAILED(rv) || !appShellService) {
            std::cerr << "Error: No se pudo obtener nsIAppShellService." << std::endl;
            XRE_TermEmbedding();
            return 1;
        }

        // 3. Crear la URI
        nsCOMPtr<nsIURI> uri;
        rv = NS_NewURI(getter_AddRefs(uri), "https://example.com");
        if (NS_FAILED(rv)) {
            std::cerr << "Error: No se pudo crear nsIURI." << std::endl;
            XRE_TermEmbedding();
            return 1;
        }

        // 4. Crear la ventana de nivel superior con la URL ya asignada
        nsCOMPtr<nsIAppWindow> appWindow;
        rv = appShellService->CreateTopLevelWindow(
            nullptr,
            uri,
            nsIWebBrowserChrome::CHROME_ALL,
            1024,
            768,
            getter_AddRefs(appWindow)
        );
        if (NS_FAILED(rv) || !appWindow) {
            std::cerr << "Error: Falló CreateTopLevelWindow." << std::endl;
            XRE_TermEmbedding();
            return 1;
        }

        // 5. Hacer visible la ventana GTK
        nsCOMPtr<nsIBaseWindow> baseWindow = do_QueryInterface(appWindow);
        if (baseWindow) {
            baseWindow->SetVisibility(true);
        }

        std::cout << "Ventana abierta. Cargando https://example.com..." << std::endl;

        // 6. Obtener nsIAppShell directamente como servicio y ejecutar el loop
        nsCOMPtr<nsIAppShell> appShell =
            do_GetService("@mozilla.org/widget/appshell/gtk;1", &rv);
        if (NS_SUCCEEDED(rv) && appShell) {
            appShell->Run();
        } else {
            std::cerr << "Error: No se pudo iniciar nsIAppShell." << std::endl;
        }
    } // Los nsCOMPtr se destruyen aquí

    std::cout << "Cerrando MuonicJS..." << std::endl;
    XRE_TermEmbedding();
    return 0;
}
