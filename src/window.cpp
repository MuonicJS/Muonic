#include <gtk/gtk.h>
#include <iostream>

#include "nsXPCOM.h" // <--- ESTA LÍNEA DEBE IR PRIMERO
#include "nsIWebBrowser.h"
#include "nsIBaseWindow.h"
#include "nsIWebNavigation.h"
#include "nsComponentManagerUtils.h"
#include "nsIURI.h"
#include "nsNetUtil.h"
#include "nsIPrincipal.h"

void SetupGeckoInWindow(GtkWidget* window) {
    nsCOMPtr<nsIWebBrowser> webBrowser = do_CreateInstance("@mozilla.org/embedding/browser/nsWebBrowser;1");
    if (!webBrowser) {
        std::cerr << "Error: No se pudo crear nsIWebBrowser" << std::endl;
        return;
    }

    nsCOMPtr<nsIBaseWindow> baseWindow = do_QueryInterface(webBrowser);
    if (!baseWindow) {
        std::cerr << "Error: No se pudo obtener nsIBaseWindow" << std::endl;
        return;
    }

    void* nativeWindow = (void*)window;

    nsresult rv = baseWindow->InitWindow(nativeWindow, nullptr, 0, 0, 1024, 768);
    if (NS_FAILED(rv)) {
        std::cerr << "Error: Falló InitWindow de Gecko" << std::endl;
        return;
    }

    rv = baseWindow->Create();
    if (NS_FAILED(rv)) {
        std::cerr << "Error: Falló Create de Gecko" << std::endl;
        return;
    }

    rv = baseWindow->SetVisibility(true);
    if (NS_FAILED(rv)) {
        std::cerr << "Error: Falló SetVisibility de Gecko" << std::endl;
        return;
    }

    nsCOMPtr<nsIWebNavigation> webNav = do_QueryInterface(webBrowser);
    if (webNav) {
        nsCOMPtr<nsIURI> uri;
        
        // Ajuste 3: Usar la sintaxis moderna de nsString ("_ns")
        rv = NS_NewURI(getter_AddRefs(uri), "https://example.com");
        if (NS_FAILED(rv)) {
            std::cerr << "Error: No se pudo crear el nsIURI" << std::endl;
            return;
        }

        // Ajuste del SystemPrincipal sin nsContentUtils
        nsCOMPtr<nsIPrincipal> sysPrincipal = do_CreateInstance("@mozilla.org/systemprincipal;1");
        
        // Ajuste 1: Namespace correcto para LoadURIOptions
        nsIWebNavigation::LoadURIOptions options;
        options.mTriggeringPrincipal = sysPrincipal;
        
        // Ajuste 2: Pasarlo por referencia, no por puntero
        rv = webNav->LoadURI(uri, options);
        if (NS_SUCCEEDED(rv)) {
            std::cout << "Cargando URL en Gecko..." << std::endl;
        } else {
            std::cerr << "Error: Falló LoadURI" << std::endl;
        }
    }
}
