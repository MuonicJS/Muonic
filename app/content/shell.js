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

    // 2. Crear el iframe dinámicamente con el contexto exacto
    let url = env.get("MUONIC_ENTRY_URL");
    const binPath = env.get("MUONIC_BIN_PATH");
    const container = document.getElementById("container");
    const frame = document.createElementNS("http://w3.org", "iframe");
    frame.id = "webview";
    frame.style.cssText = "border: none; width: 100%; height: 100%; flex: 1;";

    if (!url || url === "chrome://muonic/content/welcome.html") {
      let finalUrl = "chrome://muonic/content/welcome.html";
      if (binPath) {
        finalUrl += "?bin=" + encodeURIComponent(binPath);
      }
      frame.src = finalUrl;
    } else {
      frame.setAttribute("type", "content");
      frame.src = url;
    }

    container.appendChild(frame);
  } catch (e) {
    dump("[MuonicJS Error] " + e + "\n");
  }
});
