#include <gtk/gtk.h>
#include "nsXPCOM.h"
#include "nsIWebBrowser.h"
#include "nsIBaseWindow.h"
#include "nsIWebNavigation.h"
#include "nsComponentManagerUtils.h"
#include <iostream>

void SetupGeckoInWindow(GtkWidget* window);

int main(int argc, char *argv[]) {
    gtk_init(&argc, &argv);

    // ⚠️ ROUTE WARNING ⚠️
    // This route assumes that you execute the binary from the root of the project.
    // If you run from inside build (cd build && ./muonic), use: "../vendor/gecko/bin/libxul.so"
    const char* libxul_path = "./vendor/gecko/bin/libxul.so";
    
    FILE* testFile = fopen(libxul_path, "r");
    if (!testFile) {
        std::cerr << "Error: No se encuentra libxul.so en la ruta: " << libxul_path << std::endl;
        return 1;
    }
    fclose(testFile);

    nsresult rv = NS_InitXPCOM(nullptr, nullptr, nullptr);
    if (NS_FAILED(rv)) {
        std::cerr << "Error: No se pudo inicializar XPCOM." << std::endl;
        return 1;
    }

    GtkWidget *window = gtk_window_new(GTK_WINDOW_TOPLEVEL);
    gtk_window_set_title(GTK_WINDOW(window), "MuonicJS - Hola Mundo");
    gtk_window_set_default_size(GTK_WINDOW(window), 1024, 768);
    g_signal_connect(window, "destroy", G_CALLBACK(gtk_main_quit), NULL);

    gtk_widget_realize(window);

    SetupGeckoInWindow(window);

    gtk_widget_show_all(window);
    gtk_main();

    std::cout << "Cerrando MuonicJS..." << std::endl;
    NS_ShutdownXPCOM(nullptr);

    return 0;
}
