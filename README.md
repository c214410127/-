# 踩地雷（Python Flask 前端 × C 後端，subprocess 整合）

## 架構

- **Browser**：顯示棋盤、點擊/右鍵插旗
- **Flask（中介層）**：接 API → `subprocess` 呼叫 C → 回傳 JSON
- **C（核心引擎）**：pointer + `malloc/free` 動態二維陣列 + Queue(BFS) 自動展開

## 需求

- Python 3
- MinGW gcc

## 1) 編譯 C 後端（MinGW gcc）

在專案根目錄執行：

```powershell
cd .\minesweeper-flask-c\c_backend
gcc -O2 -std=c11 -Wall -Wextra -o minesweeper.exe .\minesweeper.c
```

成功後應該會看到 `c_backend/minesweeper.exe`。

## 2) 安裝 Flask

在專案根目錄執行：

```powershell
cd .\minesweeper-flask-c
python -m pip install -r .\requirements.txt
```

## 3) 啟動 Web

```powershell
cd .\minesweeper-flask-c
python .\app.py
```

瀏覽器開 `http://127.0.0.1:5000/`。

## 狀態保存（符合 subprocess 非常駐）

每一局會存成 `games/<game_id>.bin`，Flask 每次呼叫 C 都帶 `state_path`：

- **Allocation**：`Cell **board` 先 `malloc(rows * sizeof(Cell*))`，再逐列 `malloc(cols * sizeof(Cell))`
- **Deallocation**：先 `free(board[r])` 再 `free(board)`

