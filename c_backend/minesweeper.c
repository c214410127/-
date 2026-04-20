#define _CRT_SECURE_NO_WARNINGS

#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

typedef struct Cell {
  uint8_t isMine;
  uint8_t isRevealed;
  uint8_t isFlagged;
  uint8_t neighborMines;
} Cell;

typedef struct Game {
  int rows;
  int cols;
  int mines;
  int revealedCount;
  int flaggedCount;
  int status; // 0=playing, 1=win, 2=lose
  Cell **board; // dynamic 2D array (pointer-to-pointer)
} Game;

typedef struct Pos {
  int r;
  int c;
} Pos;

typedef struct Queue {
  Pos *data;
  int head;
  int tail;
  int size;
  int cap;
} Queue;

static void q_init(Queue *q, int cap) {
  q->data = (Pos *)malloc((size_t)cap * sizeof(Pos));
  q->head = 0;
  q->tail = 0;
  q->size = 0;
  q->cap = cap;
}

static void q_free(Queue *q) {
  free(q->data);
  q->data = NULL;
  q->cap = 0;
  q->head = q->tail = q->size = 0;
}

static int q_empty(const Queue *q) { return q->size == 0; }

static void q_push(Queue *q, Pos p) {
  if (q->size >= q->cap) return; // should not happen if sized correctly
  q->data[q->tail] = p;
  q->tail = (q->tail + 1) % q->cap;
  q->size++;
}

static Pos q_pop(Queue *q) {
  Pos p = q->data[q->head];
  q->head = (q->head + 1) % q->cap;
  q->size--;
  return p;
}

static uint32_t xorshift32(uint32_t *state) {
  uint32_t x = *state;
  x ^= x << 13;
  x ^= x >> 17;
  x ^= x << 5;
  *state = x;
  return x;
}

static int in_bounds(const Game *g, int r, int c) {
  return r >= 0 && r < g->rows && c >= 0 && c < g->cols;
}

static void game_free(Game *g) {
  if (!g) return;
  if (g->board) {
    for (int r = 0; r < g->rows; r++) {
      free(g->board[r]);
    }
    free(g->board);
  }
  g->board = NULL;
}

static int game_alloc(Game *g, int rows, int cols) {
  g->rows = rows;
  g->cols = cols;
  g->board = (Cell **)malloc((size_t)rows * sizeof(Cell *));
  if (!g->board) return 0;
  for (int r = 0; r < rows; r++) {
    g->board[r] = (Cell *)malloc((size_t)cols * sizeof(Cell));
    if (!g->board[r]) {
      for (int rr = 0; rr < r; rr++) free(g->board[rr]);
      free(g->board);
      g->board = NULL;
      return 0;
    }
    memset(g->board[r], 0, (size_t)cols * sizeof(Cell));
  }
  return 1;
}

static void place_mines(Game *g, uint32_t seed) {
  uint32_t st = seed ? seed : (uint32_t)time(NULL);
  int placed = 0;
  while (placed < g->mines) {
    int r = (int)(xorshift32(&st) % (uint32_t)g->rows);
    int c = (int)(xorshift32(&st) % (uint32_t)g->cols);
    if (g->board[r][c].isMine) continue;
    g->board[r][c].isMine = 1;
    placed++;
  }
}

static void compute_neighbors(Game *g) {
  static const int dr[8] = {-1,-1,-1, 0,0, 1,1,1};
  static const int dc[8] = {-1, 0, 1,-1,1,-1,0,1};
  for (int r = 0; r < g->rows; r++) {
    for (int c = 0; c < g->cols; c++) {
      if (g->board[r][c].isMine) {
        g->board[r][c].neighborMines = 0;
        continue;
      }
      int cnt = 0;
      for (int k = 0; k < 8; k++) {
        int rr = r + dr[k];
        int cc = c + dc[k];
        if (in_bounds(g, rr, cc) && g->board[rr][cc].isMine) cnt++;
      }
      g->board[r][c].neighborMines = (uint8_t)cnt;
    }
  }
}

static void check_win(Game *g) {
  int total = g->rows * g->cols;
  int safe = total - g->mines;
  if (g->revealedCount >= safe && g->status == 0) g->status = 1;
}

static void reveal_bfs(Game *g, int r0, int c0) {
  Queue q;
  q_init(&q, g->rows * g->cols);
  q_push(&q, (Pos){r0, c0});

  static const int dr[8] = {-1,-1,-1, 0,0, 1,1,1};
  static const int dc[8] = {-1, 0, 1,-1,1,-1,0,1};

  while (!q_empty(&q)) {
    Pos p = q_pop(&q);
    if (!in_bounds(g, p.r, p.c)) continue;
    Cell *cell = &g->board[p.r][p.c];
    if (cell->isRevealed || cell->isFlagged) continue;
    cell->isRevealed = 1;
    g->revealedCount++;

    if (cell->neighborMines != 0) continue;
    for (int k = 0; k < 8; k++) {
      int rr = p.r + dr[k];
      int cc = p.c + dc[k];
      if (!in_bounds(g, rr, cc)) continue;
      Cell *n = &g->board[rr][cc];
      if (n->isRevealed || n->isFlagged) continue;
      if (n->isMine) continue;
      q_push(&q, (Pos){rr, cc});
    }
  }

  q_free(&q);
}

static void do_reveal(Game *g, int r, int c) {
  if (!in_bounds(g, r, c)) return;
  if (g->status != 0) return;
  Cell *cell = &g->board[r][c];
  if (cell->isRevealed || cell->isFlagged) return;

  if (cell->isMine) {
    cell->isRevealed = 1;
    g->status = 2;
    return;
  }

  if (cell->neighborMines == 0) {
    reveal_bfs(g, r, c);
  } else {
    cell->isRevealed = 1;
    g->revealedCount++;
  }
  check_win(g);
}

static void do_flag(Game *g, int r, int c) {
  if (!in_bounds(g, r, c)) return;
  if (g->status != 0) return;
  Cell *cell = &g->board[r][c];
  if (cell->isRevealed) return;
  if (cell->isFlagged) {
    cell->isFlagged = 0;
    g->flaggedCount--;
  } else {
    cell->isFlagged = 1;
    g->flaggedCount++;
  }
}

static int save_game(const char *path, const Game *g) {
  FILE *fp = fopen(path, "wb");
  if (!fp) return 0;

  uint32_t magic = 0x4D534757; // 'MSGW'
  uint32_t ver = 1;
  fwrite(&magic, sizeof(magic), 1, fp);
  fwrite(&ver, sizeof(ver), 1, fp);
  fwrite(&g->rows, sizeof(int), 1, fp);
  fwrite(&g->cols, sizeof(int), 1, fp);
  fwrite(&g->mines, sizeof(int), 1, fp);
  fwrite(&g->revealedCount, sizeof(int), 1, fp);
  fwrite(&g->flaggedCount, sizeof(int), 1, fp);
  fwrite(&g->status, sizeof(int), 1, fp);
  for (int r = 0; r < g->rows; r++) {
    fwrite(g->board[r], sizeof(Cell), (size_t)g->cols, fp);
  }
  fclose(fp);
  return 1;
}

static int load_game(const char *path, Game *g) {
  FILE *fp = fopen(path, "rb");
  if (!fp) return 0;

  uint32_t magic = 0, ver = 0;
  if (fread(&magic, sizeof(magic), 1, fp) != 1) { fclose(fp); return 0; }
  if (fread(&ver, sizeof(ver), 1, fp) != 1) { fclose(fp); return 0; }
  if (magic != 0x4D534757 || ver != 1) { fclose(fp); return 0; }

  int rows = 0, cols = 0;
  fread(&rows, sizeof(int), 1, fp);
  fread(&cols, sizeof(int), 1, fp);
  memset(g, 0, sizeof(*g));
  if (!game_alloc(g, rows, cols)) { fclose(fp); return 0; }

  fread(&g->mines, sizeof(int), 1, fp);
  fread(&g->revealedCount, sizeof(int), 1, fp);
  fread(&g->flaggedCount, sizeof(int), 1, fp);
  fread(&g->status, sizeof(int), 1, fp);
  for (int r = 0; r < g->rows; r++) {
    if (fread(g->board[r], sizeof(Cell), (size_t)g->cols, fp) != (size_t)g->cols) {
      fclose(fp);
      game_free(g);
      return 0;
    }
  }
  fclose(fp);
  return 1;
}

static int json_get_int(const char *s, const char *key, int defv) {
  char pat[64];
  snprintf(pat, sizeof(pat), "\"%s\"", key);
  const char *p = strstr(s, pat);
  if (!p) return defv;
  p = strchr(p, ':');
  if (!p) return defv;
  p++;
  while (*p == ' ' || *p == '\t') p++;
  int v = defv;
  if (sscanf(p, "%d", &v) == 1) return v;
  return defv;
}

static int json_get_str(const char *s, const char *key, char *out, size_t out_sz) {
  char pat[64];
  snprintf(pat, sizeof(pat), "\"%s\"", key);
  const char *p = strstr(s, pat);
  if (!p) return 0;
  p = strchr(p, ':');
  if (!p) return 0;
  p++;
  while (*p == ' ' || *p == '\t') p++;
  if (*p != '\"') return 0;
  p++;
  const char *q = strchr(p, '\"');
  if (!q) return 0;
  size_t n = (size_t)(q - p);
  if (n + 1 > out_sz) return 0;
  memcpy(out, p, n);
  out[n] = '\0';
  return 1;
}

static const char *status_str(int st) {
  if (st == 0) return "playing";
  if (st == 1) return "win";
  return "lose";
}

static void print_state_json(const Game *g) {
  int flags_left = g->mines - g->flaggedCount;
  printf("{\"rows\":%d,\"cols\":%d,\"mines\":%d,\"flags_left\":%d,\"status\":\"%s\",\"board_view\":[",
         g->rows, g->cols, g->mines, flags_left, status_str(g->status));
  for (int r = 0; r < g->rows; r++) {
    if (r) printf(",");
    printf("[");
    for (int c = 0; c < g->cols; c++) {
      if (c) printf(",");
      const Cell *cell = &g->board[r][c];
      if (cell->isFlagged && g->status == 0) {
        printf("\"F\"");
      } else if (!cell->isRevealed && g->status == 0) {
        printf("\"H\"");
      } else if (cell->isMine) {
        printf("\"M\"");
      } else {
        printf("%u", (unsigned)cell->neighborMines);
      }
    }
    printf("]");
  }
  printf("]}\n");
}

static void print_error_json(const char *msg) {
  // keep it JSON so Flask can surface it if needed
  printf("{\"error\":\"");
  for (const char *p = msg; *p; p++) {
    if (*p == '\"' || *p == '\\') putchar('\\');
    if (*p == '\n' || *p == '\r') continue;
    putchar(*p);
  }
  printf("\"}\n");
}

int main(void) {
  char buf[8192];
  size_t n = fread(buf, 1, sizeof(buf) - 1, stdin);
  buf[n] = '\0';

  char cmd[32] = {0};
  char state_path[512] = {0};
  if (!json_get_str(buf, "cmd", cmd, sizeof(cmd))) {
    print_error_json("missing cmd");
    return 2;
  }
  if (!json_get_str(buf, "state_path", state_path, sizeof(state_path))) {
    print_error_json("missing state_path");
    return 2;
  }

  if (strcmp(cmd, "new") == 0) {
    Game g;
    memset(&g, 0, sizeof(g));
    g.rows = json_get_int(buf, "rows", 9);
    g.cols = json_get_int(buf, "cols", 9);
    g.mines = json_get_int(buf, "mines", 10);
    if (g.rows <= 0 || g.cols <= 0 || g.mines <= 0) {
      print_error_json("invalid rows/cols/mines");
      return 2;
    }
    if (!game_alloc(&g, g.rows, g.cols)) {
      print_error_json("malloc failed");
      return 3;
    }
    g.status = 0;
    place_mines(&g, (uint32_t)time(NULL));
    compute_neighbors(&g);
    if (!save_game(state_path, &g)) {
      game_free(&g);
      print_error_json("save failed");
      return 4;
    }
    print_state_json(&g);
    game_free(&g);
    return 0;
  }

  Game g;
  memset(&g, 0, sizeof(g));
  if (!load_game(state_path, &g)) {
    print_error_json("load failed (game not found?)");
    return 5;
  }

  if (strcmp(cmd, "reveal") == 0) {
    int r = json_get_int(buf, "r", -1);
    int c = json_get_int(buf, "c", -1);
    do_reveal(&g, r, c);
    if (!save_game(state_path, &g)) {
      game_free(&g);
      print_error_json("save failed");
      return 4;
    }
    print_state_json(&g);
    game_free(&g);
    return 0;
  }

  if (strcmp(cmd, "flag") == 0) {
    int r = json_get_int(buf, "r", -1);
    int c = json_get_int(buf, "c", -1);
    do_flag(&g, r, c);
    if (!save_game(state_path, &g)) {
      game_free(&g);
      print_error_json("save failed");
      return 4;
    }
    print_state_json(&g);
    game_free(&g);
    return 0;
  }

  if (strcmp(cmd, "state") == 0) {
    print_state_json(&g);
    game_free(&g);
    return 0;
  }

  game_free(&g);
  print_error_json("unknown cmd");
  return 2;
}

