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
});
