const gameId = window.__GAME_ID__;
const boardEl = document.getElementById("board");
const statusEl = document.getElementById("status");
const flagsLeftEl = document.getElementById("flagsLeft");
const errEl = document.getElementById("err");

function showError(msg) {
  errEl.hidden = false;
  errEl.textContent = msg;
}

function clearError() {
  errEl.hidden = true;
  errEl.textContent = "";
}

function cellClassForValue(v) {
  if (v === "H") return "cell";
  if (v === "F") return "cell flag";
  if (v === "M") return "cell mine revealed";
  if (v === 0) return "cell revealed";
  if (typeof v === "number") return `cell revealed n${v}`;
  return "cell";
}

function cellTextForValue(v) {
  if (v === "H") return "";
  if (v === "F") return "⚑";
  if (v === "M") return "✹";
  if (v === 0) return "";
  if (typeof v === "number") return String(v);
  return "";
}

function render(state) {
  statusEl.textContent = state.status;
  flagsLeftEl.textContent = String(state.flags_left);

  boardEl.innerHTML = "";
  for (let r = 0; r < state.rows; r++) {
    for (let c = 0; c < state.cols; c++) {
      const v = state.board_view[r][c];
      const btn = document.createElement("div");
      btn.className = cellClassForValue(v);
      btn.textContent = cellTextForValue(v);
      btn.setAttribute("role", "button");
      btn.setAttribute("aria-label", `cell ${r},${c}`);

      btn.addEventListener("click", async () => {
        if (state.status !== "playing") return;
        clearError();
        const res = await fetch("/api/reveal", {
          method: "POST",
          headers: { "Content-Type": "application/json" },
          body: JSON.stringify({ game_id: gameId, r, c }),
        });
        const data = await res.json();
        if (!res.ok) return showError(data.error || "reveal 失敗");
        render(data);
      });

      btn.addEventListener("contextmenu", async (e) => {
        e.preventDefault();
        if (state.status !== "playing") return;
        clearError();
        const res = await fetch("/api/flag", {
          method: "POST",
          headers: { "Content-Type": "application/json" },
          body: JSON.stringify({ game_id: gameId, r, c }),
        });
        const data = await res.json();
        if (!res.ok) return showError(data.error || "flag 失敗");
        render(data);
      });

      boardEl.appendChild(btn);
    }
  }
}

async function load() {
  clearError();
  const res = await fetch(`/api/state?game_id=${encodeURIComponent(gameId)}`);
  const data = await res.json();
  if (!res.ok) return showError(data.error || "讀取狀態失敗");
  render(data);
}

load().catch((e) => showError(String(e)));

