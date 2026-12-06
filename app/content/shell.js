window.addEventListener("DOMContentLoaded", function () {
  try {
    const env = Components.classes["@mozilla.org/process/environment;1"]
                          .getService(Components.interfaces.nsIEnvironment);

    // 1. Aplicar configuración de ventana desde muonic.json
    const title = env.get("MUONIC_WIN_TITLE");
    const width = parseInt(env.get("MUONIC_WIN_WIDTH"), 10);
    const height = parseInt(env.get("MUONIC_WIN_HEIGHT"), 10);
    const frameMode = env.get("MUONIC_WIN_FRAME");

    if (title) {
      document.title = title;
      document.documentElement.setAttribute("title", title);
    }
    if (width > 0 && height > 0) {
      window.resizeTo(width, height);
    }
    if (frameMode === "0") {
      document.documentElement.setAttribute("hidechrome", "true");
    }

    // 2. Preparar el iframe
    const appDir = env.get("MUONIC_APP_DIR");
    const entryFile = env.get("MUONIC_ENTRY_FILE") || "index.html";
    const binPath = env.get("MUONIC_BIN_PATH");
    const container = document.getElementById("container");

    // 🔥 CORRECCIÓN: El namespace de HTML es w3.org/1999/xhtml, no w3.org
    const frame = document.createElementNS("http://www.w3.org/1999/xhtml", "iframe");
    frame.id = "webview";
    frame.style.cssText = "border: none; width: 100%; height: 100%; flex: 1;";

    if (!appDir) {
      // Sin proyecto: mostrar pantalla de bienvenida
      let finalUrl = "chrome://muonic/content/welcome.html";
      if (binPath) {
        finalUrl += "?bin=" + encodeURIComponent(binPath);
      }
      frame.src = finalUrl;
    } else {
      // Montar la carpeta del proyecto del usuario como resource://muonic-app/
      const ioService = Components.classes["@mozilla.org/network/io-service;1"]
                                  .getService(Components.interfaces.nsIIOService);
      const resHandler = ioService.getProtocolHandler("resource")
                                  .QueryInterface(Components.interfaces.nsIResProtocolHandler);

      const dirFile = Components.classes["@mozilla.org/file/local;1"]
                                .createInstance(Components.interfaces.nsIFile);
      dirFile.initWithPath(appDir);

      const dirURI = ioService.newFileURI(dirFile);
      resHandler.setSubstitution("muonic-app", dirURI);

      frame.src = "resource://muonic-app/" + entryFile;
    }

    container.appendChild(frame);
  } catch (e) {
    console.error("[MuonicJS Error] " + e);
  }
});
