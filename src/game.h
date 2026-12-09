/*
 * game.h - contratos compartilhados entre os dois blocos do projeto.
 *
 * Pedro A (Mundo e Visual): main.c, level.c, render.c, scenery.c
 * Pedro B (Gameplay e IA):  player.c, weapon.c, door.c, enemy_ai.c, collision.c, progress.c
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

#include "platform.h"     /* GLUT/OpenGL de cada sistema (Windows, Linux, macOS) */
#include "anim.h"         /* animacoes por quadros-chave (glm), usadas no render.c */

/* ---------- Limites ---------- */
#define LEVEL_MAX_W   96
#define LEVEL_MAX_H   96
#define MAX_ENEMIES   90
#define MAX_BULLETS   128
#define MAX_PICKUPS   32
#define MAX_DOORS     32
#define PATH_MAX_LEN      256

/* ---------- Armas e golpes ---------- */
#define STUN_TIME       2.5f   /* atordoamento (punho, arma arremessada e, depois, portas) */
#define EXECUTE_TIME    1.0f   /* jogador travado enquanto executa um derrubado (punho; taco e faca
                                  sao mais rapidos: coluna execute da tabela do weapon.c) */
#define BULLET_RADIUS   0.06f
#define THROW_RADIUS    0.15f
/* Hitbox corpo a corpo: retangulo colado na frente do corpo. Meio comprimento (na
 * direcao do golpe) depende de quem bate; a largura e a mesma. Alcance de frente
 * (centro a centro) = raio + 2 * meio comprimento + raio da vitima:
 * jogador 0.35 + 0.70 + 0.35 = 1.40; inimigo 0.35 + 0.36 + 0.35 = 1.06. */
#define PLAYER_MELEE_HALF_LEN 0.35f
#define ENEMY_MELEE_HALF_LEN  0.18f
#define MELEE_HALF_WID        0.30f  /* 0.6 de lado (o corpo mede 0.7) */

/* Municao cheia de cada arma de fogo (armas no chao da fase e inimigos comecam assim).
 * Tempo entre tiros, balas por tiro e espalhamento ficam na tabela do weapon.c. */
#define PISTOL_AMMO     10
#define SHOTGUN_AMMO     6
#define RIFLE_AMMO      24
#define PICKUP_RADIUS  0.5f   /* distancia para pegar uma arma do chao (jogador e inimigo) */

/* ---------- Portas vaivem ---------- */
#define DOOR_OPEN_SPEED  8.0f  /* open vai de 0 a 1 (e volta) em ~0.12 s */
#define DOOR_CLOSE_DELAY 1.5f  /* tempo aberta, com a passagem livre, antes de fechar */

/* ---------- Esquiva (tecla E; mecanica criativa) ----------
 * Pulo rapido na direcao do WASD (parado: na direcao da mira). Nos primeiros DODGE_IFRAMES
 * segundos o jogador e invulneravel (i-frames): bala, golpe e arma arremessada passam por ele.
 * Depois ainda desliza ate DODGE_TIME (vulneravel, sem poder atacar) e so pode esquivar de
 * novo apos DODGE_COOLDOWN, contado a partir do inicio da esquiva. */
#define DODGE_TIME      0.30f
#define DODGE_SPEED     9.0f    /* 9.0 * 0.30 = 2.7 celulas */
#define DODGE_IFRAMES   0.25f
#define DODGE_COOLDOWN  1.20f

/* ---------- Basico ---------- */
typedef struct { float x, y; } Vec2;

/* ---------- Fase ---------- */
/* PROP = movel; VOID = fora do mapa (espaco no arquivo): bloqueia tudo e nao e desenhado */
/* TILE_WINDOW: janela (%). Barra o movimento como parede, mas tiro, visao e arma arremessada
 * passam (como por cima de um movel baixo); desenhada como parede baixa + vidro. */
typedef enum { TILE_FLOOR, TILE_WALL, TILE_DOOR, TILE_PROP, TILE_VOID, TILE_WINDOW } TileType;

/* ---------- Cenario: pisos e moveis (tabelas no scenery.c) ----------
 * O piso de cada celula e o movel que esta nela vem do arquivo da fase (um caractere cada).
 * Por enquanto o desenho e so cor e caixa; textura e modelo .OBJ entram preenchendo os
 * campos 'texture' e 'model' das tabelas, sem mexer no formato nem na logica. */
typedef struct {
    char        glyph;            /* caractere no arquivo da fase */
    const char *name;
    float       colorA[3];        /* o piso e um xadrez de duas cores (cor de teste da textura) */
    float       colorB[3];
    const char *texture;          /* futuro: arquivo da textura (NULL = so cor) */
} FloorInfo;

typedef struct {
    char        glyph;            /* caractere (minusculo) no arquivo da fase */
    const char *name;
    int         tall;             /* 1 = alto: bloqueia movimento, tiros e visao como parede;
                                     0 = baixo: so bloqueia o movimento (tiro e visao passam) */
    float       height;           /* altura da caixa de teste */
    float       size;             /* lado da base da caixa, ate 1.0 (a celula) */
    float       color[3];
    const char *model;            /* arquivo .obj (NULL = caixa de cor) */
    int         span;             /* celulas de largura do modelo em x (0 ou 1 = uma; 2 = duas) */
} PropInfo;

typedef struct {
    int   tx, ty;        /* celula da porta */
    float open;          /* 0 = fechada, 1 = aberta; a partir de 0.5 vira passagem */
    int   horizontal;    /* 1 = paredes a esquerda e a direita (atravessa-se em y) */
    int   side;          /* +1/-1: lado para onde a folha gira (oposto a quem empurrou) */
    int   mirror;        /* 1 = segunda folha de um par de portas seguidas: dobradica na
                            outra ponta, abre girando ao contrario da primeira */
    float closeTimer;    /* > 0: aberta ou abrindo; conta so com a passagem livre */
    int   byPlayer;      /* 1 = empurrada pelo jogador (so ai atordoa) */
} Door;

typedef struct {
    int      w, h;
    TileType tiles[LEVEL_MAX_H][LEVEL_MAX_W];
    unsigned char floorKind[LEVEL_MAX_H][LEVEL_MAX_W];  /* indice na tabela de pisos (scenery.c) */
    unsigned char propKind[LEVEL_MAX_H][LEVEL_MAX_W];   /* indice na tabela de moveis; so vale em TILE_PROP */
    Vec2     playerSpawn;
    Door     doors[MAX_DOORS];
    int      doorCount;
} Level;

/* ---------- Armas e entidades ---------- */
/* WEAPON_NONE = punho: corpo a corpo que atordoa em vez de matar. */
typedef enum { WEAPON_NONE, WEAPON_BAT, WEAPON_PISTOL, WEAPON_SHOTGUN, WEAPON_RIFLE, WEAPON_KNIFE,
               WEAPON_COUNT } WeaponType;

/* Acao que trava a entidade por um tempo. O render usa o progresso
 * (1 - actionTimer / actionDuration) para animar; a logica nao depende do desenho. */
typedef enum { ACTION_NONE, ACTION_EXECUTE, ACTION_DODGE } ActionType;

typedef enum {
    AI_PATROL,    /* vai e volta entre start e goal */
    AI_CHASE,     /* segue o caminho ate lastSeen; volta a patrulhar quando lostTimer zera */
    AI_ATTACK,    /* atira (arma de fogo) ou bate (corpo a corpo) */
    AI_STUNNED,   /* atordoado (porta, punho, arremesso); a arma cai no chao */
    AI_UNARMED,   /* sem arma: vai ate a arma mais proxima (BFS) ou fica parado; nunca usa punho */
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

    ActionType action;         /* ACTION_NONE = livre para agir */
    float      actionTimer;    /* tempo restante da acao */
    float      actionDuration; /* duracao total (para calcular o progresso da animacao) */
    int        actionTarget;   /* indice do inimigo alvo (execucao) */
    Vec2       dodgeDir;       /* direcao (unitaria) da esquiva em andamento */
    float      dodgeCooldown;  /* tempo ate poder esquivar de novo (so o jogador usa) */

    /* usado so pelos inimigos (state e stateTimer tambem marcam o jogador atordoado) */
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
    int        targetPickup;   /* AI_UNARMED: indice da arma no chao que esta indo pegar (-1 = nenhuma) */

    /* atirador fixo da EL INFIERNO ('B' no mapa): nao anda, municao infinita, so morre no
     * corpo a corpo; alterna escopeta x2, pistola x4 e rajadas de rifle x3 (enemy_ai.c) */
    int        boss;
    int        bossStep;       /* posicao na sequencia de armas (BOSS_SEQ) */
    int        bossPhase;      /* BOSS_IDLE / BOSS_AIMING (linha de aviso) / BOSS_FIRING (rajada) */
    float      bossTimer;      /* pausa, aviso ou rajada: tempo restante */
    float      bossAim;        /* direcao travada no comeco do aviso (o tiro sai por ela) */
} Entity;

enum { BOSS_IDLE, BOSS_AIMING, BOSS_FIRING };

/* Todo golpe e um "Bullet": a bala da arma de fogo, a hitbox do corpo a corpo e a
 * arma arremessada. Os tres acertam so o lado oposto e somem no primeiro acerto. */
typedef enum {
    SHOT_BULLET,   /* anda pela reta ate a parede */
    SHOT_MELEE,    /* retangulo parado na frente da entidade por pouco tempo */
    SHOT_THROWN    /* arma arremessada: anda pela reta e vira Pickup onde cair */
} ShotKind;

typedef enum { EFFECT_KILL, EFFECT_STUN } ShotEffect;

typedef struct {
    Vec2       pos, vel;
    int        alive;
    int        fromPlayer;     /* 1 = tiro do jogador, 0 = de inimigo */
    ShotKind   kind;
    ShotEffect effect;
    Vec2       origin, end;    /* a reta do disparo (ja cortada pela parede) */
    float      angle;          /* direcao da reta / rotacao da hitbox */
    float      timer;          /* vida restante da hitbox corpo a corpo */
    float      halfLen;        /* meio comprimento da hitbox (jogador e inimigo diferem) */
    float      delay;          /* bala atrasada: espera (nao anda, nao acerta, nao aparece)
                                  e sai da posicao atual do dono quando chega a zero */
    int        owner;          /* quem golpeou: -1 = jogador, >= 0 = indice do inimigo,
                                  -2 = ninguem; a hitbox acompanha o dono enquanto existe e
                                  a bala atrasada sai de onde ele estiver */
    WeaponType weapon;         /* arma arremessada */
    int        ammo;           /* municao que ela leva */
} Bullet;

typedef struct {
    Vec2       pos;
    WeaponType weapon;
    int        ammo;
    int        alive;
} Pickup;

/* ---------- Sons (tabela de arquivos e volumes no audio.c) ----------
 * Para um som novo: um nome aqui (antes de SND_COUNT) e uma linha na tabela SOUNDS. */
typedef enum {
    SND_PISTOL, SND_SHOTGUN, SND_RIFLE,     /* disparo de cada arma de fogo */
    SND_BAT_SWING,                          /* golpe de taco (acertando ou nao) */
    SND_BAT_HIT,                            /* taco acertou alguem */
    SND_PUNCH,                              /* soco acertou alguem */
    SND_EXECUTE,                            /* comeco da execucao */
    SND_DODGE,                              /* comeco da esquiva */
    SND_THROW,                              /* arma arremessada (botao direito) */
    SND_NONE = -1,
    SND_COUNT = SND_THROW + 1
} SoundId;

/* ---------- Modo dificil (H no menu liga/desliga; g.hardMode) ---------- */
#define HARD_REACT_MULT   0.8f    /* tempo de reacao dos inimigos (metade) */
#define HARD_RANGE_MULT   1.5f    /* alcance da visao e distancia de tiro dos inimigos */
#define HARD_AIM_SPREAD   4.0f    /* erro de mira dos inimigos, em graus (+-) */
                                  /* + o jogador pega a arma com metade da municao (player.c) */

/* ---------- Atirador fixo da EL INFIERNO ('B') ---------- */
#define BOSS_CLOSE        2.5f    /* jogador mais perto que isso: ele para de atacar */
#define BOSS_WARN_TIME    0.5f    /* a linha de aviso aparece por esse tempo antes de cada tiro */
#define BOSS_BURST_TIME   0.3f    /* rajada do rifle */
#define BOSS_AIM_SPREAD   3.0f    /* erro de mira, em graus (+-) */
#define BOSS_SHOTGUN_MULT 3.0f    /* o leque da escopeta dele e 3 vezes o normal */

/* ---------- Jogo ---------- */
typedef enum { STATE_MENU, STATE_PLAYING, STATE_DEAD, STATE_LEVEL_CLEAR, STATE_WIN,
               STATE_PAUSED, STATE_OPTIONS } GameState;

/* Setas do teclado: o GLUT as entrega por outra funcao; viram codigos acima do ASCII. */
#define KEY_UP    128
#define KEY_DOWN  129
#define KEY_LEFT  130
#define KEY_RIGHT 131

typedef struct {
    int  keys[256];            /* teclas pressionadas */
    Vec2 mouseWorld;           /* mouse projetado no chao */
    int  mouseLeft, mouseRight;
    int  mouseX, mouseY;       /* mouse na janela, em pixels, origem em cima a esquerda (a mira do ui.c e a camera de olhar usam) */
    int  look;                 /* Shift segurado (ou Q, em keys): a camera avanca para onde o mouse aponta */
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
    int       levelStartScore; /* pontos ao comecar a fase: reiniciar (R) volta a este valor */
    int       menuSel;         /* fase destacada no menu (0 = primeira) */
    int       pauseSel;        /* item destacado no menu de pausa */
    int       optSel;          /* linha destacada no menu de opcoes */
    int       optCapture;      /* 1 = o menu de opcoes espera a nova tecla da acao em optSel */
    GameState optionsReturn;   /* para onde o menu de opcoes volta (menu inicial ou pausa) */

    int       modifier;        /* gancho da mecanica criativa (0 = nenhuma) */
    int       showShotLines;   /* desenha a reta de cada tiro (tecla T liga/desliga) */
    int       hardMode;        /* modo dificil (H no menu); vale ate desligar */

    Input     input;
    float     time;
} Game;

extern Game g;

/* ---------- settings.c: teclas, acessibilidade e arquivo de opcoes ---------- */
typedef enum { ACT_UP, ACT_DOWN, ACT_LEFT, ACT_RIGHT, ACT_DODGE, ACT_EXECUTE, ACT_COUNT } Action;
#define COLOR_MODES 5       /* normal, protanopia, deuteranopia, tritanopia, alto contraste */

typedef struct {
    unsigned char keys[ACT_COUNT];   /* tecla de cada acao */
    int colorMode;                   /* indice da paleta */
    int enemyRing;                   /* anel no chao sob os personagens */
    int reduceFlash;                 /* 1 = sem efeitos que piscam */
    int uiSize;                      /* 0 pequeno, 1 normal, 2 grande */
} Settings;

/* Cores que dependem do modo (jogador, inimigo, esquiva, tiros e as cores do HUD). */
typedef struct {
    float player[3], enemy[3], dodge[3], accent[3], light[3], bad[3], good[3], gold[3], enemyShot[3];
} Palette;

extern Settings cfg;
extern const char *settings_path;       /* arquivo gravado a cada mudanca (NULL = nao grava) */
int  action_down(Action a);             /* a tecla da acao esta apertada? */
const Palette *palette(void);
int  key_is_reserved(unsigned char key);
void key_name(unsigned char key, char *out, int n);
int  bind_key(Action a, unsigned char key);   /* 0 = tecla reservada; tecla em uso: as duas acoes trocam */
void settings_defaults(void);
int  settings_save(const char *path);
int  settings_load(const char *path);
int  options_rows(void);
void options_row_text(int i, char *label, char *value, int n);
const char *options_message(void);      /* aviso curto (ex.: tecla reservada) ou NULL */
void options_open(GameState from);      /* abre o menu de opcoes; volta para 'from' ao sair */
void options_key(unsigned char key);    /* teclas do menu de opcoes */

/* ---------- ui.c: menu, HUD, mira e telas de fim (spritesheet assets/textures/ui.tga) ---------- */
void ui_init(void);                     /* carrega o spritesheet (depois de criar a janela) */
void ui_hud(void);                      /* HUD, mira e telas de fim, por cima da cena 3D */
void ui_menu(void);                     /* menu de selecao de fase */
void ui_options(void);                  /* menu de opcoes em tela cheia (vindo do menu inicial) */
int  ui_ready(void);                    /* 1 se o spritesheet carregou (senao o cursor do sistema fica visivel) */

/* ---------- audio.c (A): sons globais e musica ---------- */
int  audio_init(void);                  /* 1 = ok; sem dispositivo de som o jogo segue mudo */
void audio_shutdown(void);
void audio_play(SoundId id);            /* toca um efeito (varios podem se sobrepor) */
void audio_music(int on);               /* liga/pausa a musica; religada, continua de onde parou */

/* ---------- main.c (A) ---------- */
void update(float dt);                  /* chama os updates abaixo conforme g.state */

/* ---------- progress.c (B): lista de fases, menu e transicoes de estado ---------- */
int  level_count(void);                 /* quantas fases tem o menu (tabela LEVELS no progress.c) */
int  level_secret(void);                /* indice da fase secreta (EL INFIERNO): Y no menu, so no modo dificil */
const char *level_name(int index);
void game_start_level(int index);       /* carrega a fase; a pontuacao volta a g.levelStartScore */
void progress_update(void);             /* todos os inimigos mortos: fase concluida ou vitoria */
void progress_key(unsigned char key);   /* teclas do menu, da pausa e das telas de fim (nao do jogo em si) */
int  progress_escape(void);             /* Esc conforme o estado; 1 = sair do jogo (so no menu inicial) */
int  enemies_alive(void);

/* ---------- level.c (A) ---------- */
int  level_load(Level *lv, const char *path);  /* 1 = ok; tambem cria inimigos e itens em g */
int  level_is_solid(const Level *lv, int tx, int ty);       /* bloqueia o movimento (parede, porta fechada, movel) */
int  level_blocks_sight(const Level *lv, int tx, int ty);   /* bloqueia tiro e visao (nao: movel baixo, janela, vazio) */
Vec2 tile_center(int tx, int ty);

/* ---------- texture.c (A): leitor de TGA, sem OpenGL (a textura e criada no render.c) ---------- */
#define TEX_MAX_SIDE 512
typedef struct { int w, h; unsigned char *rgba; } TexImage;   /* rgba: buffer interno, vale ate a proxima chamada */
int tga_load(const char *path, TexImage *out);                /* 1 = ok (TGA tipo 2, 24 ou 32 bits) */

/* ---------- model.c (A): leitor de .obj, sem OpenGL (a display list e criada no render.c) ---------- */
#define MODEL_MAX_TRIS 4096
typedef struct {
    int   tris;
    float pos[MODEL_MAX_TRIS][9];    /* 3 vertices x (x,y,z) por triangulo */
    float nor[MODEL_MAX_TRIS][9];    /* uma normal por vertice */
    float col[MODEL_MAX_TRIS][3];    /* cor chapada do triangulo (Kd do .mtl) */
    float uv[MODEL_MAX_TRIS][6];     /* coordenadas de textura (u,v) dos 3 vertices; so com 'texture' */
    char  texture[96];               /* caminho do .tga (map_Kd do .mtl); vazio = so cor chapada */
    float min[3], max[3];            /* caixa que envolve o modelo */
} ModelData;
int model_parse(const char *path, ModelData *out);   /* 1 = ok; 0 = arquivo ausente ou invalido */

/* ---------- scenery.c (A): tabelas de pisos e moveis ---------- */
int  floor_count(void);
const FloorInfo *floor_info(int kind);
int  floor_from_glyph(char c);          /* indice do piso, ou -1 se o caractere nao e piso */
int  prop_count(void);
const PropInfo *prop_info(int kind);
int  prop_from_glyph(char c);           /* indice do movel, ou -1 se o caractere nao e movel */

/* ---------- render.c (A) ---------- */
void render_init(void);
void render(void);
Vec2 screen_to_world(int mx, int my);   /* gluUnProject no plano do chao */

/* ---------- player.c (B) ---------- */
void player_update(float dt);           /* movimento, mira, ataque, troca (botao direito), execucao (espaco) */

/* ---------- door.c (B) ---------- */
void doors_update(float dt);            /* empurrar abre, o giro atordoa, fecha sozinha */

/* ---------- weapon.c (B) ---------- */
void bullets_update(float dt);          /* move balas e armas arremessadas, aplica acertos */
void weapon_attack(Entity *who, Vec2 target, int fromPlayer);  /* atira ou bate com a arma atual */
void weapon_throw(Entity *who, Vec2 target, int fromPlayer);   /* arremessa a arma atual (punho nao) */
int  melee_would_hit(const Entity *who, Vec2 target, const Entity *victim); /* golpe agora acertaria? */
int  weapon_is_ranged(WeaponType w);    /* arma de fogo (pistola, escopeta, rifle) */
void drop_weapon(Entity *e);            /* larga a arma atual no chao, com a municao que sobrou */
float weapon_execute_time(WeaponType w); /* duracao da execucao com a arma na mao */
float weapon_cooldown(WeaponType w);     /* tempo entre ataques (o render anima o golpe por ele) */
int  is_hittable(const Entity *e);      /* vivo e de pe: derrubado so morre por execucao */
void entity_stun(Entity *e);
void entity_kill(Entity *e);
void stun_update(Entity *e, float dt);  /* conta o atordoamento; a IA chama em AI_STUNNED */

/* ---------- enemy_ai.c (B) ---------- */
void enemies_update(float dt);
void make_noise(Vec2 pos);              /* alerta quem tem pos dentro do circulo de audicao */
int  can_see(const Entity *e, Vec2 target);    /* circulo de visao + line_of_sight */
int  find_path(const Level *lv, Vec2 from, Vec2 to, Vec2 *out, int maxLen); /* BFS; retorna o tamanho */

/* ---------- collision.c (B) ---------- */
int  circle_vs_circle(Vec2 a, float ra, Vec2 b, float rb);
void resolve_circle_level(Vec2 *pos, float r, const Level *lv);  /* empurra para fora das paredes */
int  line_of_sight(const Level *lv, Vec2 a, Vec2 b);             /* 1 = nada barra a VISAO (movel baixo nao barra) */
int  line_clear(const Level *lv, Vec2 a, Vec2 b);                /* 1 = nada barra o MOVIMENTO (movel barra) */
Vec2 raycast_level(const Level *lv, Vec2 a, Vec2 dir, float maxDist); /* ponto onde a reta bate em algo solido (movimento) */
Vec2 raycast_shot(const Level *lv, Vec2 a, Vec2 dir, float maxDist);  /* idem para tiros: passa por cima de movel baixo */
Vec2 raycast_throw(const Level *lv, Vec2 a, Vec2 dir, float maxDist); /* idem para a arma arremessada: passa pela janela */
int  rect_vs_circle(Vec2 center, float angle, float halfLen, float halfWid, Vec2 p, float r);

#endif
