function openExternalUrl(url) {
  try {
    const ioService = Components.classes["@mozilla.org/network/io-service;1"]
                                .getService(Components.interfaces.nsIIOService);
    const ssm = Components.classes["@mozilla.org/scriptsecuritymanager;1"]
                          .getService(Components.interfaces.nsIScriptSecurityManager);
    const extProtocol = Components.classes["@mozilla.org/uriloader/external-protocol-service;1"]
                                  .getService(Components.interfaces.nsIExternalProtocolService);

    const uri = ioService.newURI(url, null, null);
    const principal = ssm.getSystemPrincipal();
    extProtocol.loadURI(uri, principal);
  } catch (e) {
    console.error("No se pudo abrir la URL externa:", e);
  }
}

window.addEventListener("DOMContentLoaded", () => {
  // 1. Detectar versión real de Gecko
  const rvMatch = navigator.userAgent.match(/rv:([0-9.]+)/);
  if (rvMatch) {
    document.getElementById("v-gecko").textContent = "v" + rvMatch[1];
  }

  // 2. Detectar plataforma
  if (navigator.platform) {
    document.getElementById("v-os").textContent = navigator.platform;
  }

  // 3. Mostrar ruta real del binario si viene por parámetro ?bin=
  const params = new URLSearchParams(window.location.search);
  const binPath = params.get("bin");
  if (binPath) {
    document.getElementById("cli-bin").textContent = binPath;
  }

  // 4. Interceptar enlaces externos (Repository, Gecko Runtime, etc.) para abrirlos en el navegador del OS
  document.querySelectorAll('a[href^="https://"]').forEach(link => {
    link.addEventListener("click", (e) => {
      e.preventDefault();
      openExternalUrl(link.getAttribute("href"));
    });
  });
});
