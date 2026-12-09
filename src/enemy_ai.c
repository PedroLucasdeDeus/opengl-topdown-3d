/* enemy_ai.c - inteligencia artificial dos inimigos.
 *
 * Maquina de estados finitos (AIState): patrulha, perseguicao, ataque (so o atirador),
 * atordoado, sem arma e morto. Cada inimigo tem tres circulos: corpo (colisao), visao
 * (precisa de linha de visada) e audicao (atravessa paredes, reage a tiros). O caminho ate
 * qualquer lugar e a busca em largura (BFS) na grade da fase.
 */
#include <math.h>
#include <string.h>
#include "game.h"

/* Velocidades em celulas por segundo (o jogador anda a 4.5); tempos em segundos; distancias em celulas. */
#define PATROL_SPEED   2.4f
#define CHASE_SPEED    4.2f
#define LOST_TIME      3.0f    /* persegue por tanto tempo depois de perder o jogador de vista */
#define REACT_TIME     0.35f   /* tempo de reacao antes do primeiro golpe/tiro */
#define RANGED_RANGE   11.0f    /* distancia para parar e atirar */
#define ATTACK_SLACK   1.0f    /* histerese: sai de ATTACK so com o jogador 1 celula alem do alcance de entrada */
#define REPATH_TIME    0.5f    /* intervalo para recalcular o caminho */
#define ARRIVE_DIST    0.2f    /* a que distancia do alvo conta como "chegou" */
#define WAYPOINT_DIST  0.12f   /* a que distancia do ponto do caminho passa para o ponto seguinte */

/* Distancia euclidiana entre dois pontos do plano. */
static float dist(Vec2 a, Vec2 b)
{
    float dx = b.x - a.x, dy = b.y - a.y;
    return sqrtf(dx * dx + dy * dy);
}

/* ---------- busca em largura (BFS) ---------- */

/* Celula por onde o inimigo pode andar: dentro do mapa e nao e parede nem movel (o inimigo
 * contorna). Porta conta como caminho mesmo fechada, porque o inimigo a empurra ao encostar
 * (door.c). O atalho (clear_path) usa line_clear, que e barrada pela porta fechada e por
 * movel; a visao usa line_of_sight, que o movel baixo nao barra. */
static int walkable(const Level *lv, int tx, int ty)
{
    if (tx < 0 || ty < 0 || tx >= lv->w || ty >= lv->h) return 0;
    return lv->tiles[ty][tx] != TILE_WALL && lv->tiles[ty][tx] != TILE_PROP &&
           lv->tiles[ty][tx] != TILE_VOID && lv->tiles[ty][tx] != TILE_WINDOW;
}

/* Busca em largura (BFS, breadth-first search): menor caminho entre duas celulas andando nas
 * 4 direcoes. Devolve quantos pontos escreveu
 * em out: o centro de cada celula do caminho (sem a celula de partida) e, no ultimo, o
 * ponto 'to' exato. Devolve 0 se nao ha caminho ou se ele nao cabe em maxLen.
 * Portas contam como caminho (ver walkable). */
int find_path(const Level *lv, Vec2 from, Vec2 to, Vec2 *out, int maxLen)
{
    /* a grade vira um vetor 1D: indice = y * largura + x. parent[c] = de qual celula se chegou
     * em c (-1 = ainda nao visitada, tambem serve de "visitado"); queue = fila da BFS.
     * 'static' para nao estourar a pilha com tamanhos desse porte. */
    static int parent[LEVEL_MAX_W * LEVEL_MAX_H];
    static int queue[LEVEL_MAX_W * LEVEL_MAX_H];
    static const int DX[4] = { 1, -1, 0, 0 };
    static const int DY[4] = { 0, 0, 1, -1 };
    int w = lv->w, cells = lv->w * lv->h;
    int sx = (int)floorf(from.x), sy = (int)floorf(from.y);
    int tx = (int)floorf(to.x),   ty = (int)floorf(to.y);
    int head = 0, tail = 0, i, n, cur;

    if (!walkable(lv, sx, sy) || !walkable(lv, tx, ty)) return 0;
    if (sx == tx && sy == ty) {
        if (maxLen < 1) return 0;
        out[0] = to;
        return 1;
    }

    for (i = 0; i < cells; i++) parent[i] = -1;
    parent[sy * w + sx] = sy * w + sx;      /* a partida e pai de si mesma */
    queue[tail++] = sy * w + sx;

    /* expande a fila em ondas (head = proxima a sair, tail = onde entra); para ao alcancar o destino */
    while (head < tail && parent[ty * w + tx] < 0) {
        int c = queue[head++], cx = c % w, cy = c / w;
        for (i = 0; i < 4; i++) {
            int nx = cx + DX[i], ny = cy + DY[i];
            if (!walkable(lv, nx, ny) || parent[ny * w + nx] >= 0) continue;
            parent[ny * w + nx] = c;
            queue[tail++] = ny * w + nx;
        }
    }
    if (parent[ty * w + tx] < 0) return 0;

    /* reconstroi o caminho seguindo os pais: conta os passos voltando do destino ate a partida,
     * depois preenche out de tras para frente */
    for (n = 0, cur = ty * w + tx; cur != sy * w + sx; cur = parent[cur]) n++;
    if (n > maxLen) return 0;
    for (i = n - 1, cur = ty * w + tx; i >= 0; i--, cur = parent[cur])
        out[i] = tile_center(cur % w, cur / w);
    out[n - 1] = to;
    return n;
}

/* ---------- visao e audicao ---------- */

/* Modo dificil: visao e distancia de tiro maiores. */
static float range_mult(void) { return g.hardMode ? HARD_RANGE_MULT : 1.0f; }

/* Visao do inimigo: o alvo esta dentro do circulo de visao e ha linha de visada livre. */
int can_see(const Entity *e, Vec2 target)
{
    if (dist(e->pos, target) > e->visionRadius * range_mult()) return 0;
    return line_of_sight(&g.level, e->pos, target);
}

/* Poe o inimigo em perseguicao ate 'where' (onde viu ou ouviu o jogador). */
static void alert(Entity *e, Vec2 where)
{
    e->state = AI_CHASE;
    e->lastSeen = where;
    e->lostTimer = LOST_TIME;
    e->pathLen = 0;
    e->repathTimer = 0;
}

/* Quem esta patrulhando ou perseguindo e tem o ponto dentro do circulo de audicao ouve,
 * mesmo atras de parede. Quem ja esta atacando ja sabe onde o jogador esta. */
void make_noise(Vec2 pos)
{
    int i;
    for (i = 0; i < g.enemyCount; i++) {
        Entity *e = &g.enemies[i];
        if (!e->alive) continue;
        if (e->state != AI_PATROL && e->state != AI_CHASE) continue;
        if (dist(e->pos, pos) <= e->hearingRadius) alert(e, pos);
    }
}

/* ---------- movimento ---------- */

/* O corpo (circulo de raio r) passa em linha reta de a ate b? Testa o raio central e dois
 * raios deslocados de um raio para cada lado (n = vetor perpendicular a a->b, de tamanho r),
 * para o corpo nao raspar na quina de uma parede. */
static int clear_path(Vec2 a, Vec2 b, float r)
{
    Vec2 n, a1, b1, a2, b2;
    float len = dist(a, b);
    if (len < 1e-4f) return 1;
    n.x = -(b.y - a.y) / len * r;
    n.y =  (b.x - a.x) / len * r;
    a1.x = a.x + n.x; a1.y = a.y + n.y; b1.x = b.x + n.x; b1.y = b.y + n.y;
    a2.x = a.x - n.x; a2.y = a.y - n.y; b2.x = b.x - n.x; b2.y = b.y - n.y;
    return line_clear(&g.level, a, b) &&
           line_clear(&g.level, a1, b1) && line_clear(&g.level, a2, b2);
}

/* Anda um passo em direcao a 'target' seguindo o caminho da BFS (path[], pathIndex = proximo
 * ponto a alcancar). Devolve 1 ao chegar. */
static int move_toward(Entity *e, Vec2 target, float speed, float dt)
{
    Vec2 wp, d;
    float len, step;
    int stale;

    if (dist(e->pos, target) < ARRIVE_DIST) return 1;

    /* recalcula o caminho de tempos em tempos, ou se o alvo andou (stale: o fim do caminho
     * ficou longe do alvo atual), ou se o caminho acabou */
    e->repathTimer -= dt;
    stale = e->pathLen > 0 && dist(e->path[e->pathLen - 1], target) > 0.6f;
    if (e->repathTimer <= 0 || stale || (e->pathLen > 0 && e->pathIndex >= e->pathLen)) {
        e->pathLen = find_path(&g.level, e->pos, target, e->path, PATH_MAX_LEN);
        e->pathIndex = 0;
        e->repathTimer = REPATH_TIME;
    }
    if (e->pathLen == 0) return 0;                    /* sem caminho: espera */

    /* atalho: a BFS anda celula a celula (em escada); pula para o ponto seguinte se o corpo passa direto
     * ate ele, para o movimento ficar mais natural (diagonais) */
    while (e->pathIndex + 1 < e->pathLen &&
           clear_path(e->pos, e->path[e->pathIndex + 1], e->radius))
        e->pathIndex++;

    wp = e->path[e->pathIndex];            /* wp = waypoint, o ponto do caminho que se persegue */
    if (dist(e->pos, wp) < WAYPOINT_DIST && ++e->pathIndex >= e->pathLen) return 1;
    wp = e->path[e->pathIndex];

    d.x = wp.x - e->pos.x;
    d.y = wp.y - e->pos.y;
    len = sqrtf(d.x * d.x + d.y * d.y);
    if (len < 1e-4f) return 0;
    step = speed * dt < len ? speed * dt : len;       /* nao passa do ponto */
    e->pos.x += d.x / len * step;
    e->pos.y += d.y / len * step;
    e->angle = e->legsAngle = atan2f(d.y, d.x);     /* olha e anda para o mesmo lado */
    e->walkPhase += step;                           /* anima as pernas pela distancia andada */
    resolve_circle_level(&e->pos, e->radius, &g.level);
    return 0;
}

/* ---------- estados ---------- */

static int is_ranged(const Entity *e) { return weapon_is_ranged(e->weapon); }

/* ---------- sem arma: buscar a mais proxima ---------- */

/* Entra em AI_UNARMED: sem arma, vai buscar uma no chao. */
static void set_unarmed(Entity *e)
{
    e->state = AI_UNARMED;
    e->targetPickup = -1;
    e->stateTimer = 0;        /* procura uma arma ja no proximo quadro */
    e->pathLen = 0;
    e->repathTimer = 0;
}

/* Arma de fogo vazia nao serve (o inimigo largaria de novo na hora). */
static int usable(const Pickup *p)
{
    return p->alive && (!weapon_is_ranged(p->weapon) || p->ammo > 0);
}

/* Arma no chao com o menor caminho (BFS) ate o inimigo, nao a mais perto em linha reta:
 * uma arma atras da parede pode estar perto, mas longe de andar. -1 = nenhuma alcancavel. */
static int nearest_pickup(const Entity *e)
{
    static Vec2 tmp[PATH_MAX_LEN];
    int i, best = -1, bestLen = 0;
    for (i = 0; i < g.pickupCount; i++) {
        int n;
        if (!usable(&g.pickups[i])) continue;
        n = find_path(&g.level, e->pos, g.pickups[i].pos, tmp, PATH_MAX_LEN);
        if (n > 0 && (best < 0 || n < bestLen)) { best = i; bestLen = n; }
    }
    return best;
}

/* Estado AI_UNARMED: escolhe a arma de menor caminho, anda ate ela e pega; armado, volta a perseguir. */
static void unarmed_update(Entity *e, float dt)
{
    Pickup *p;

    /* reavalia de tempos em tempos (outro pode ter pegado a arma, ou uma nova caiu) */
    e->stateTimer -= dt;
    if (e->stateTimer <= 0) {
        e->targetPickup = nearest_pickup(e);
        e->stateTimer = REPATH_TIME;
    }
    if (e->targetPickup < 0) return;                       /* nenhuma arma: fica parado */

    p = &g.pickups[e->targetPickup];
    if (!usable(p)) { e->targetPickup = -1; e->stateTimer = 0; return; }   /* sumiu: procura outra */

    if (dist(e->pos, p->pos) <= PICKUP_RADIUS) {
        e->weapon = p->weapon;
        e->ammo = p->ammo;
        p->alive = 0;
        alert(e, g.player.pos);                            /* armado de novo: vai atras do jogador */
    } else {
        move_toward(e, p->pos, CHASE_SPEED, dt);
    }
}

/* So o atirador usa: o corpo a corpo decide pelo melee_would_hit. */
static int in_attack_range(const Entity *e, float d)
{
    return is_ranged(e) && d <= RANGED_RANGE * range_mult();
}

/* Um passo da maquina de estados finitos (FSM) do inimigo. Transicoes:
 *   PATROL --viu/ouviu--> CHASE --atirador a alcance--> ATTACK (espera REACT_TIME e atira)
 *   CHASE --LOST_TIME sem ver--> PATROL;  ATTACK --perdeu de vista ou longe--> CHASE
 *   qualquer estado --atordoado--> STUNNED --levantou sem arma--> UNARMED --pegou arma--> CHASE
 * O corpo a corpo nao passa por ATTACK: persegue e golpeia no instante em que acertaria. */
static void enemy_update(Entity *e, float dt)
{
    int sees;
    float d;

    if (!e->alive || e->state == AI_DEAD) return;
    if (e->cooldown > 0) e->cooldown -= dt;

    if (e->state == AI_STUNNED) {
        stun_update(e, dt);
        if (e->state != AI_STUNNED) set_unarmed(e);   /* levantou sem a arma (caiu no chao) */
        return;
    }

    /* acabou a municao: larga a arma vazia e vai procurar outra (nunca luta de punho) */
    if (is_ranged(e) && e->ammo <= 0) drop_weapon(e);
    if (e->weapon == WEAPON_NONE && e->state != AI_UNARMED) set_unarmed(e);
    if (e->state == AI_UNARMED) { unarmed_update(e, dt); return; }   /* desarmado nao ataca */

    sees = g.player.alive && can_see(e, g.player.pos);   /* visao: circulo + linha de visada */
    d = dist(e->pos, g.player.pos);

    /* corpo a corpo: golpeia no instante em que o golpe acertaria (mesma hitbox do
     * weapon_attack), sem tempo de reacao e sem parar de perseguir */
    if (!is_ranged(e) && e->weapon != WEAPON_NONE && sees && e->cooldown <= 0 &&
        melee_would_hit(e, g.player.pos, &g.player)) {
        weapon_attack(e, g.player.pos, 0);
        if (e->state == AI_PATROL) alert(e, g.player.pos);
    }

    switch (e->state) {
    case AI_PATROL:
        if (sees) { alert(e, g.player.pos); break; }
        {
            Vec2 target = e->goingToGoal ? e->goal : e->start;
            if (move_toward(e, target, PATROL_SPEED, dt)) {
                if (dist(e->start, e->goal) > 0.1f) e->goingToGoal = !e->goingToGoal;
                e->pathLen = 0;
                e->repathTimer = 0;
            }
        }
        break;

    case AI_CHASE:
        if (sees) {
            e->lastSeen = g.player.pos;
            e->lostTimer = LOST_TIME;
            if (in_attack_range(e, d)) {      /* so o atirador para para atacar */
                e->state = AI_ATTACK;
                e->stateTimer = REACT_TIME * (g.hardMode ? HARD_REACT_MULT : 1.0f);
                break;
            }
        } else {
            e->lostTimer -= dt;
            if (e->lostTimer <= 0) {          /* desistiu: a mesma BFS leva de volta a rota */
                e->state = AI_PATROL;
                e->pathLen = 0;
                e->repathTimer = 0;
                break;
            }
        }
        move_toward(e, e->lastSeen, CHASE_SPEED, dt);
        break;

    case AI_ATTACK:
        if (!sees) { e->state = AI_CHASE; e->lostTimer = LOST_TIME; break; }
        e->lastSeen = g.player.pos;
        e->lostTimer = LOST_TIME;
        /* o jogador se afastou alem do alcance (com ATTACK_SLACK de folga): volta a perseguir */
        if (!in_attack_range(e, d - ATTACK_SLACK)) { e->state = AI_CHASE; break; }
        e->angle = atan2f(g.player.pos.y - e->pos.y, g.player.pos.x - e->pos.x);
        e->stateTimer -= dt;
        if (e->stateTimer <= 0) weapon_attack(e, g.player.pos, 0);
        break;

    default:
        break;
    }
}

/* Atualiza todos os inimigos, um por quadro. */
void enemies_update(float dt)
{
    int i;
    for (i = 0; i < g.enemyCount; i++)
        enemy_update(&g.enemies[i], dt);
}
