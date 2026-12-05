/*
 * game.h - contratos compartilhados entre os dois blocos do projeto.
 *
 * Pedro A (Mundo e Visual): main.c, level.c, render.c
 * Pedro B (Gameplay e IA):  player.c, enemy_ai.c, collision.c
 *
 * Convencoes:
 *  - O jogo acontece no plano do chao: Vec2.x = X do OpenGL, Vec2.y = Z do OpenGL.
 *    O Y do OpenGL (altura) so e usado pelo render.c.
 *  - Cada celula da grade mede 1.0. A celula (tx, ty) tem centro em (tx + 0.5, ty + 0.5).
 *  - Angulos em radianos, 0 aponta para +x, calculados com atan2f.
 *  - Estado global unico (Game g), porque os callbacks do GLUT nao recebem parametros extras.
 *  - Vetores de tamanho fixo, sem malloc. Elemento morto = alive 0.
 */
#ifndef GAME_H
#define GAME_H

#include <GL/freeglut.h>

/* ---------- Limites ---------- */
#define LEVEL_MAX_W   48
#define LEVEL_MAX_H   48
#define MAX_ENEMIES   32
#define MAX_BULLETS   128
#define MAX_PICKUPS   32
#define MAX_DOORS     32
#define PATH_MAX_LEN      256

/* ---------- Basico ---------- */
typedef struct { float x, y; } Vec2;

/* ---------- Fase ---------- */
typedef enum { TILE_FLOOR, TILE_WALL, TILE_DOOR } TileType;

typedef struct {
    int   tx, ty;        /* celula da porta */
    float open;          /* 0 = fechada, 1 = aberta */
    int   horizontal;    /* orientacao, para desenhar e colidir */
} Door;

typedef struct {
    int      w, h;
    TileType tiles[LEVEL_MAX_H][LEVEL_MAX_W];
    Vec2     playerSpawn;
    Door     doors[MAX_DOORS];
    int      doorCount;
} Level;

/* ---------- Armas e entidades ---------- */
typedef enum { WEAPON_NONE, WEAPON_BAT, WEAPON_PISTOL, WEAPON_SHOTGUN } WeaponType;

typedef enum {
    AI_PATROL,    /* vai e volta entre start e goal */
    AI_CHASE,     /* segue o caminho ate lastSeen; volta a patrulhar quando lostTimer zera */
    AI_ATTACK,    /* atira (arma de fogo) ou bate (corpo a corpo) */
    AI_STUNNED,   /* atordoado por porta */
    AI_DEAD
} AIState;

typedef struct {
    Vec2       pos, vel;
    float      angle;          /* direcao do corpo (mira / para onde olha) */
    float      legsAngle;      /* direcao das pernas (segue o movimento) */
    float      walkPhase;      /* fase da animacao das pernas; avanca com a velocidade */
    float      radius;         /* circulo do corpo (colisao) */
    int        alive;
    WeaponType weapon;
    int        ammo;
    float      cooldown;       /* tempo ate poder atacar de novo */

    /* usado so pelos inimigos */
    AIState    state;
    float      stateTimer;
    float      visionRadius;   /* circulo de visao (360 graus), exige line_of_sight */
    float      hearingRadius;  /* circulo de audicao, atravessa paredes */
    float      lostTimer;      /* tempo restante de perseguicao sem ver o jogador */
    Vec2       lastSeen;       /* ultima posicao conhecida do jogador */
    Vec2       start, goal;    /* rota de patrulha (ida e volta) */
    int        goingToGoal;    /* 1 = indo para goal, 0 = voltando para start */
    Vec2       path[PATH_MAX_LEN]; /* caminho da BFS, celula a celula */
    int        pathLen, pathIndex;
    float      repathTimer;    /* intervalo para recalcular a BFS */
} Entity;

typedef struct {
    Vec2 pos, vel;
    int  alive;
    int  fromPlayer;           /* 1 = tiro do jogador, 0 = de inimigo */
} Bullet;

typedef struct {
    Vec2       pos;
    WeaponType weapon;
    int        ammo;
    int        alive;
} Pickup;

/* ---------- Jogo ---------- */
typedef enum { STATE_MENU, STATE_PLAYING, STATE_DEAD, STATE_LEVEL_CLEAR, STATE_WIN } GameState;

typedef struct {
    int  keys[256];            /* teclas pressionadas */
    Vec2 mouseWorld;           /* mouse projetado no chao */
    int  mouseLeft, mouseRight;
} Input;

typedef struct {
    GameState state;
    int       levelIndex;
    Level     level;

    Entity    player;
    Entity    enemies[MAX_ENEMIES];  int enemyCount;
    Bullet    bullets[MAX_BULLETS];
    Pickup    pickups[MAX_PICKUPS];  int pickupCount;

    int       score, combo;
    float     comboTimer;

    int       modifier;        /* gancho da mecanica criativa (0 = nenhuma) */

    Input     input;
    float     time;
} Game;

extern Game g;

/* ---------- main.c (A) ---------- */
void update(float dt);                  /* chama os updates abaixo conforme g.state */
void game_start_level(int index);

/* ---------- level.c (A) ---------- */
int  level_load(Level *lv, const char *path);  /* 1 = ok; tambem cria inimigos e itens em g */
int  level_is_solid(const Level *lv, int tx, int ty);
Vec2 tile_center(int tx, int ty);

/* ---------- render.c (A) ---------- */
void render_init(void);
void render(void);
Vec2 screen_to_world(int mx, int my);   /* gluUnProject no plano do chao */

/* ---------- player.c (B) ---------- */
void player_update(float dt);
void bullets_update(float dt);
void bullet_spawn(Vec2 pos, float angle, int fromPlayer);

/* ---------- enemy_ai.c (B) ---------- */
void enemies_update(float dt);
void make_noise(Vec2 pos);              /* alerta quem tem pos dentro do circulo de audicao */
int  can_see(const Entity *e, Vec2 target);    /* circulo de visao + line_of_sight */
int  find_path(const Level *lv, Vec2 from, Vec2 to, Vec2 *out, int maxLen); /* BFS; retorna o tamanho */

/* ---------- collision.c (B) ---------- */
int  circle_vs_circle(Vec2 a, float ra, Vec2 b, float rb);
void resolve_circle_level(Vec2 *pos, float r, const Level *lv);  /* empurra para fora das paredes */
int  line_of_sight(const Level *lv, Vec2 a, Vec2 b);             /* 1 = nada no caminho */

#endif
