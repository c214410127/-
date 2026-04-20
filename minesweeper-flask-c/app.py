import json
import os
import subprocess
import uuid
from pathlib import Path

from flask import Flask, jsonify, render_template, request


APP_DIR = Path(__file__).resolve().parent
GAMES_DIR = APP_DIR / "games"
C_BACKEND_DIR = APP_DIR / "c_backend"
EXE_PATH = C_BACKEND_DIR / "minesweeper.exe"

DEFAULT_ROWS = 9
DEFAULT_COLS = 9
DEFAULT_MINES = 10


def _ensure_dirs() -> None:
    GAMES_DIR.mkdir(parents=True, exist_ok=True)


def _call_c_backend(payload: dict) -> dict:
    if not EXE_PATH.exists():
        raise RuntimeError(
            f"找不到 C 後端執行檔：{EXE_PATH}。請先在 c_backend 編譯成 minesweeper.exe"
        )

    inp = (json.dumps(payload, ensure_ascii=False) + "\n").encode("utf-8")
    proc = subprocess.run(
        [str(EXE_PATH)],
        input=inp,
        capture_output=True,
        timeout=5,
        cwd=str(APP_DIR),
    )

    stdout = proc.stdout.decode("utf-8", errors="replace").strip()
    stderr = proc.stderr.decode("utf-8", errors="replace").strip()

    if proc.returncode != 0:
        raise RuntimeError(f"C 後端錯誤 (code={proc.returncode})：{stderr or stdout}")

    try:
        return json.loads(stdout)
    except json.JSONDecodeError as e:
        raise RuntimeError(f"C 回傳不是 JSON：{stdout[:2000]}") from e


app = Flask(__name__)


@app.get("/")
def index():
    return render_template(
        "index.html",
        default_rows=DEFAULT_ROWS,
        default_cols=DEFAULT_COLS,
        default_mines=DEFAULT_MINES,
    )


@app.get("/game/<game_id>")
def game(game_id: str):
    return render_template("game.html", game_id=game_id)


@app.post("/api/new")
def api_new():
    _ensure_dirs()
    body = request.get_json(force=True, silent=False) or {}
    rows = int(body.get("rows", DEFAULT_ROWS))
    cols = int(body.get("cols", DEFAULT_COLS))
    mines = int(body.get("mines", DEFAULT_MINES))

    if rows != 9 or cols != 9:
        return jsonify({"error": "本專題先固定 9x9（依你目前指定）"}), 400
    if not (1 <= mines <= 80):
        return jsonify({"error": "mines 必須介於 1..80"}), 400

    game_id = uuid.uuid4().hex
    state_path = str((GAMES_DIR / f"{game_id}.bin").as_posix())

    result = _call_c_backend(
        {
            "cmd": "new",
            "rows": rows,
            "cols": cols,
            "mines": mines,
            "state_path": state_path,
        }
    )
    return jsonify({"game_id": game_id, **result})


@app.get("/api/state")
def api_state():
    game_id = request.args.get("game_id", "")
    if not game_id:
        return jsonify({"error": "missing game_id"}), 400
    state_path = str((GAMES_DIR / f"{game_id}.bin").as_posix())
    result = _call_c_backend({"cmd": "state", "state_path": state_path})
    return jsonify(result)


@app.post("/api/reveal")
def api_reveal():
    body = request.get_json(force=True, silent=False) or {}
    game_id = body.get("game_id", "")
    r = int(body.get("r", -1))
    c = int(body.get("c", -1))
    if not game_id:
        return jsonify({"error": "missing game_id"}), 400
    state_path = str((GAMES_DIR / f"{game_id}.bin").as_posix())
    result = _call_c_backend({"cmd": "reveal", "r": r, "c": c, "state_path": state_path})
    return jsonify(result)


@app.post("/api/flag")
def api_flag():
    body = request.get_json(force=True, silent=False) or {}
    game_id = body.get("game_id", "")
    r = int(body.get("r", -1))
    c = int(body.get("c", -1))
    if not game_id:
        return jsonify({"error": "missing game_id"}), 400
    state_path = str((GAMES_DIR / f"{game_id}.bin").as_posix())
    result = _call_c_backend({"cmd": "flag", "r": r, "c": c, "state_path": state_path})
    return jsonify(result)


if __name__ == "__main__":
    _ensure_dirs()
    app.run(host="127.0.0.1", port=int(os.environ.get("PORT", "5000")), debug=True)

