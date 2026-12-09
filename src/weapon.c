/* weapon.c - armas, disparos e acertos (bloco do Pedro B).
 *
 * Todo ataque comeca com uma reta: da entidade na direcao do alvo, cortada na primeira
 * parede (raycast_level). O que acontece nela depende da arma:
 *  - arma de fogo: cada bala corre a sua reta ate a parede (a escopeta solta varias de
 *    uma vez, num padrao de angulos; o rifle espalha um pouco ao acaso);
 *  - corpo a corpo (taco ou punho): um retangulo um pouco menor que o corpo aparece colado
 *    na frente da entidade e fica parado por MELEE_TIME;
 *  - arremesso: a arma corre a reta ate um pouco antes da parede e cai no chao.
 * Os tres sao "Bullet" e acertam so o lado oposto, sumindo no primeiro acerto.
 * Taco e bala matam; punho e arma arremessada atordoam. Derrubado so morre por execucao.
 * Inimigo derrubado ou morto larga a arma no chao, com a municao que sobrou.
 */
#include <math.h>
#include <string.h>
#include "game.h"

#define RAY_MAX_DIST   60.0f
#define BULLET_SPEED   32.0f
#define THROW_SPEED    22.0f
#define THROW_MARGIN   (THROW_RADIUS + 0.1f)   /* a arma cai antes da parede, nao dentro */
#define MELEE_TIME     0.15f
#define KILL_SCORE     100
#define DEG2RAD        0.017453293f

/* ---------- tabela de armas: ajuste os valores aqui ---------- */

typedef struct {
    float        cooldown;      /* tempo entre ataques, em segundos */
    int          pellets;       /* balas por tiro (0 = corpo a corpo) */
    const float *pattern;       /* angulo de cada bala em relacao a mira, em graus (NULL = 0) */
    float        randomSpread;  /* desvio aleatorio extra de cada bala: +- graus */
    const float *delays;        /* atraso de cada bala depois do clique, em segundos (NULL = 0) */
    SoundId      sound;         /* som de cada ataque: disparo ou golpe (SND_NONE = mudo) */
    float        reach;         /* corpo a corpo: comprimento da hitbox (1 = taco e punho) */
    float        execute;       /* duracao da execucao com esta arma na mao, em segundos */
    int          thrownKills;   /* arremessada: 1 = mata e some ao acertar; 0 = atordoa e cai */
} WeaponInfo;

/* Escopeta: uma entrada por bala nas duas listas (mesmo tamanho). Para mudar o
 * espalhamento, mude o padrao; o numero de balas por tiro e o tamanho dele.
 * Os atrasos fazem algumas balas sairem um pouco depois do clique. */
static const float SHOTGUN_PATTERN[] = { -9.0f, -6.0f, -3.0f, 0.0f, 3.0f, 6.0f, 9.0f };
static const float SHOTGUN_DELAY[]   = { 0.0f, 0.03f, 0.09f, 0.0f, 0.08f, 0.0f, 0.07f };
#define SHOTGUN_PELLETS ((int)(sizeof SHOTGUN_PATTERN / sizeof SHOTGUN_PATTERN[0]))

/* Uma linha por WeaponType, na ordem do enum. A municao cheia fica no game.h.
 * Arma de fogo na execucao: o jogador a larga no chao e executa no punho (EXECUTE_TIME). */
static const WeaponInfo WEAPONS[WEAPON_COUNT] = {
    /*                        cooldown pellets          pattern          spread delays         sound          reach execute       thrownKills */
    /* WEAPON_NONE (punho) */ { 0.30f, 0,               NULL,            0.0f, NULL,          SND_NONE,      1.0f, EXECUTE_TIME, 0 },
    /* WEAPON_BAT          */ { 0.35f, 0,               NULL,            0.0f, NULL,          SND_BAT_SWING, 1.0f, 0.7f,         0 },
    /* WEAPON_PISTOL       */ { 0.25f, 1,               NULL,            0.0f, NULL,          SND_PISTOL,    1.0f, EXECUTE_TIME, 0 },
    /* WEAPON_SHOTGUN      */ { 0.80f, SHOTGUN_PELLETS, SHOTGUN_PATTERN, 2.0f, SHOTGUN_DELAY, SND_SHOTGUN,   1.0f, EXECUTE_TIME, 0 },
    /* WEAPON_RIFLE        */ { 0.09f, 1,               NULL,            3.0f, NULL,          SND_RIFLE,     1.0f, EXECUTE_TIME, 0 },
    /* WEAPON_KNIFE        */ { 0.20f, 0,               NULL,            0.0f, NULL,          SND_BAT_SWING, 0.7f, 0.5f,         1 },
};

float weapon_execute_time(WeaponType w) { return WEAPONS[w].execute; }
float weapon_cooldown(WeaponType w)     { return WEAPONS[w].cooldown; }

int weapon_is_ranged(WeaponType w) { return WEAPONS[w].pellets > 0; }
static int is_melee(WeaponType w)  { return !weapon_is_ranged(w); }

/* Gerador de numeros pseudoaleatorios proprio (congruencial linear): sempre a mesma
 * sequencia, entao os testes sao repetiveis. Devolve um valor em [-1, 1). */
static unsigned int rngState = 12345u;
static float rand_signed(void)
{
    rngState = rngState * 1664525u + 1013904223u;
    return (float)(rngState >> 8) / 8388608.0f - 1.0f;   /* 2^23: [0, 2) - 1 */
}

/* Direcao unitaria de 'from' para 'to'. Alvo em cima da entidade: usa o angulo atual. */
static Vec2 aim_dir(Vec2 from, Vec2 to, float fallbackAngle)
{
    Vec2 d = { to.x - from.x, to.y - from.y };
    float len = sqrtf(d.x * d.x + d.y * d.y);
    if (len < 1e-4f) { d.x = cosf(fallbackAngle); d.y = sinf(fallbackAngle); return d; }
    d.x /= len; d.y /= len;
    return d;
}

static float dist(Vec2 a, Vec2 b)
{
    float dx = b.x - a.x, dy = b.y - a.y;
    return sqrtf(dx * dx + dy * dy);
}

/* Primeiro espaco livre no vetor fixo de golpes (sem malloc). */
static Bullet *new_bullet(int fromPlayer, ShotKind kind, ShotEffect effect, Vec2 origin, Vec2 dir)
{
    int i;
    for (i = 0; i < MAX_BULLETS; i++) {
        Bullet *b = &g.bullets[i];
        if (b->alive) continue;
        memset(b, 0, sizeof *b);
        b->alive = 1;
        b->fromPlayer = fromPlayer;
        b->kind = kind;
        b->effect = effect;
        b->origin = origin;
        b->pos = origin;
        b->end = origin;
        b->angle = atan2f(dir.y, dir.x);
        return b;
    }
    return NULL;
}

/* A arma arremessada vira um Pickup onde caiu (reaproveita um espaco vazio). */
static void drop_pickup(Vec2 pos, WeaponType w, int ammo)
{
    int i;
    Pickup *p = NULL;
    for (i = 0; i < g.pickupCount; i++)
        if (!g.pickups[i].alive) { p = &g.pickups[i]; break; }
    if (!p) {
        if (g.pickupCount >= MAX_PICKUPS) return;
        p = &g.pickups[g.pickupCount++];
    }
    p->pos = pos;
    p->weapon = w;
    p->ammo = ammo;
    p->alive = 1;
}

/* ---------- estado das entidades ---------- */

int is_hittable(const Entity *e)
{
    /* i-frames da esquiva: so os primeiros DODGE_IFRAMES segundos da acao */
    if (e->action == ACTION_DODGE && e->actionDuration - e->actionTimer < DODGE_IFRAMES)
        return 0;
    return e->alive && e->state != AI_STUNNED && e->state != AI_DEAD;
}

void drop_weapon(Entity *e)
{
    if (e->weapon == WEAPON_NONE || e->boss) return;   /* o atirador fixo nunca larga a arma */
    drop_pickup(e->pos, e->weapon, e->ammo);   /* arma de fogo cai com a municao que sobrou */
    e->weapon = WEAPON_NONE;
    e->ammo = 0;
}

void entity_stun(Entity *e)
{
    if (e != &g.player) drop_weapon(e);         /* inimigo derrubado larga a arma */
    e->state = AI_STUNNED;
    e->stateTimer = STUN_TIME;
    e->vel.x = e->vel.y = 0;
}

void entity_kill(Entity *e)
{
    if (e != &g.player) drop_weapon(e);         /* inimigo morto larga a arma */
    e->alive = 0;
    e->state = AI_DEAD;
    if (e == &g.player) {
        g.state = STATE_DEAD;
    } else {
        g.score += KILL_SCORE;
    }
}

void stun_update(Entity *e, float dt)
{
    if (e->state != AI_STUNNED) return;
    e->stateTimer -= dt;
    if (e->stateTimer <= 0) e->state = AI_PATROL;   /* levanta e volta a patrulhar */
}

/* ---------- ataques ---------- */

/* Meio comprimento da hitbox: o jogador alcanca mais longe que os inimigos. */
static float melee_half_len(const Entity *who)
{
    float base = who == &g.player ? PLAYER_MELEE_HALF_LEN : ENEMY_MELEE_HALF_LEN;
    return base * WEAPONS[who->weapon].reach;      /* faca: hitbox mais curta que a do taco */
}

/* Centro da hitbox corpo a corpo: colado na frente do corpo, na direcao dir. Se houver
 * parede antes, recua para a frente do retangulo encostar nela (nao bate atraves da parede).
 * Usado pelo golpe de verdade (a cada quadro, para acompanhar o dono) e pelo
 * melee_would_hit: os dois nunca divergem. */
static Vec2 melee_center(const Entity *who, Vec2 dir, float halfLen)
{
    float reach = who->radius + halfLen;
    Vec2 wall = raycast_level(&g.level, who->pos, dir, reach + halfLen);
    float room = dist(who->pos, wall) - halfLen;
    Vec2 c;
    if (room < reach) reach = room > 0 ? room : 0;
    c.x = who->pos.x + dir.x * reach;
    c.y = who->pos.y + dir.y * reach;
    return c;
}

int melee_would_hit(const Entity *who, Vec2 target, const Entity *victim)
{
    Vec2 dir = aim_dir(who->pos, target, who->angle);
    float hl = melee_half_len(who);
    return is_hittable(victim) &&
           rect_vs_circle(melee_center(who, dir, hl), atan2f(dir.y, dir.x),
                          hl, MELEE_HALF_WID, victim->pos, victim->radius);
}

/* Indice que identifica quem golpeou (ver Bullet.owner). */
static int owner_index(const Entity *who)
{
    if (who == &g.player) return -1;
    if (who >= g.enemies && who < g.enemies + g.enemyCount) return (int)(who - g.enemies);
    return -2;                                   /* entidade fora do jogo (testes): nao acompanha */
}

void weapon_attack(Entity *who, Vec2 target, int fromPlayer)
{
    Vec2 dir;
    Bullet *b;

    if (who->cooldown > 0 || who->action != ACTION_NONE) return;
    dir = aim_dir(who->pos, target, who->angle);
    who->angle = atan2f(dir.y, dir.x);

    if (is_melee(who->weapon)) {
        b = new_bullet(fromPlayer, SHOT_MELEE,
                       who->weapon == WEAPON_NONE ? EFFECT_STUN : EFFECT_KILL, who->pos, dir);
        if (!b) return;
        b->halfLen = melee_half_len(who);
        b->owner = owner_index(who);
        b->pos = melee_center(who, dir, b->halfLen);
        b->end = b->pos;
        b->timer = MELEE_TIME;
        if (WEAPONS[who->weapon].sound != SND_NONE) audio_play(WEAPONS[who->weapon].sound);
    } else {
        /* um tiro gasta 1 de municao e solta 'pellets' balas, cada uma com a sua reta */
        const WeaponInfo *wi = &WEAPONS[who->weapon];
        float base = who->angle;
        float aimErr = who->boss ? BOSS_AIM_SPREAD : (!fromPlayer && g.hardMode ? HARD_AIM_SPREAD : 0.0f);
        float fan = who->boss ? BOSS_SHOTGUN_MULT : 1.0f;    /* leque da escopeta do atirador fixo */
        int k;
        if (!who->boss) {                                    /* o atirador fixo tem municao infinita */
            if (who->ammo <= 0) return;
            who->ammo--;
        }
        if (aimErr > 0) base += rand_signed() * aimErr * DEG2RAD;   /* erro de mira (o tiro todo) */
        audio_play(wi->sound);                   /* um som por tiro, nao por bala */
        for (k = 0; k < wi->pellets; k++) {
            float a = base;
            Vec2 d;
            if (wi->pattern)          a += wi->pattern[k] * fan * DEG2RAD;
            if (wi->randomSpread > 0) a += rand_signed() * wi->randomSpread * DEG2RAD;
            d.x = cosf(a);
            d.y = sinf(a);
            b = new_bullet(fromPlayer, SHOT_BULLET, EFFECT_KILL, who->pos, d);
            if (!b) break;
            b->owner = owner_index(who);
            b->delay = wi->delays ? wi->delays[k] : 0.0f;   /* > 0: sai depois (bullets_update) */
            b->end = raycast_shot(&g.level, who->pos, d, RAY_MAX_DIST);
            b->vel.x = d.x * BULLET_SPEED;
            b->vel.y = d.y * BULLET_SPEED;
        }
        if (!who->boss) make_noise(who->pos);   /* tiro faz barulho: alerta quem ouve (o do atirador fixo nao) */
    }
    who->cooldown = WEAPONS[who->weapon].cooldown;
}

void weapon_throw(Entity *who, Vec2 target, int fromPlayer)
{
    Vec2 dir, wall;
    float len;
    Bullet *b;

    if (who->weapon == WEAPON_NONE || who->action != ACTION_NONE) return;
    dir = aim_dir(who->pos, target, who->angle);
    who->angle = atan2f(dir.y, dir.x);

    /* mesma reta do tiro; o mouse so da a direcao. Cai um pouco antes da parede. Passa pela
     * janela, mas nao pode cair dentro dela (ninguem a alcancaria): recua ate sair. */
    wall = raycast_throw(&g.level, who->pos, dir, RAY_MAX_DIST);
    len = dist(who->pos, wall) - THROW_MARGIN;
    while (len > 0) {
        int tx = (int)floorf(who->pos.x + dir.x * len), ty = (int)floorf(who->pos.y + dir.y * len);
        if (g.level.tiles[ty][tx] != TILE_WINDOW) break;
        len -= 0.1f;
    }
    if (len < 0) len = 0;

    b = new_bullet(fromPlayer, SHOT_THROWN, WEAPONS[who->weapon].thrownKills ? EFFECT_KILL : EFFECT_STUN,
                   who->pos, dir);
    if (!b) return;
    audio_play(SND_THROW);
    b->end.x = who->pos.x + dir.x * len;
    b->end.y = who->pos.y + dir.y * len;
    b->vel.x = dir.x * THROW_SPEED;
    b->vel.y = dir.y * THROW_SPEED;
    b->weapon = who->weapon;
    b->ammo = who->ammo;

    who->weapon = WEAPON_NONE;
    who->ammo = 0;
}

/* ---------- atualizacao dos golpes ---------- */

static int touches(const Bullet *b, const Entity *e)
{
    if (b->kind == SHOT_MELEE)
        return rect_vs_circle(b->pos, b->angle, b->halfLen, MELEE_HALF_WID, e->pos, e->radius);
    return circle_vs_circle(b->pos, b->kind == SHOT_THROWN ? THROW_RADIUS : BULLET_RADIUS,
                            e->pos, e->radius);
}

/* Primeiro alvo do lado oposto que o golpe toca (derrubados nao contam). */
static Entity *find_target(const Bullet *b)
{
    int i;
    if (b->fromPlayer) {
        for (i = 0; i < g.enemyCount; i++)
            if (is_hittable(&g.enemies[i]) && touches(b, &g.enemies[i]))
                return &g.enemies[i];
    } else if (is_hittable(&g.player) && touches(b, &g.player)) {
        return &g.player;
    }
    return NULL;
}

/* Dono do golpe (NULL = nao acompanha ninguem). */
static Entity *shot_owner(const Bullet *b)
{
    if (b->owner == -1) return &g.player;
    if (b->owner >= 0 && b->owner < g.enemyCount) return &g.enemies[b->owner];
    return NULL;
}

static void finish(Bullet *b)
{
    if (b->kind == SHOT_THROWN) drop_pickup(b->pos, b->weapon, b->ammo);
    b->alive = 0;
}

/* Testa acerto; se acertou, aplica o efeito e encerra o golpe. */
static int try_hit(Bullet *b)
{
    Entity *hit;
    if (b->kind == SHOT_MELEE) {
        /* corpo a corpo acerta TODOS que a hitbox tocar, enquanto ela durar. Cada alvo leva
         * um golpe so: depois de acertado ele morre ou cai, e deixa de ser alvo (is_hittable).
         * O limite do laco so protege contra um alvo que continuasse atingivel. */
        int n = 0;
        while (n++ <= MAX_ENEMIES && (hit = find_target(b)) != NULL) {
            audio_play(b->effect == EFFECT_STUN ? SND_PUNCH : SND_BAT_HIT);
            if (b->effect == EFFECT_KILL) entity_kill(hit);
            else                          entity_stun(hit);
        }
        return 0;                                    /* o golpe segue ate o fim do tempo */
    }
    hit = find_target(b);
    if (!hit) return 0;
    if (hit->boss) { finish(b); return 1; }         /* bala e arremesso nao ferem o atirador fixo */
    if (b->effect == EFFECT_KILL) entity_kill(hit);
    else                          entity_stun(hit);
    if (b->kind == SHOT_THROWN && b->effect == EFFECT_KILL) b->alive = 0;   /* faca: some ao acertar */
    else                                                    finish(b);
    return 1;
}

#define MAX_SUBSTEP 0.2f   /* menor que um corpo: a bala nao "pula" um inimigo num quadro lento */

void bullets_update(float dt)
{
    int i;
    for (i = 0; i < MAX_BULLETS; i++) {
        Bullet *b = &g.bullets[i];
        if (!b->alive) continue;

        if (b->kind == SHOT_MELEE) {
            /* acompanha o dono: recoloca na frente dele, com o angulo do momento do golpe */
            Entity *o = shot_owner(b);
            if (o) {
                Vec2 dir = { cosf(b->angle), sinf(b->angle) };
                if (!is_hittable(o)) { finish(b); continue; }   /* dono morreu ou caiu */
                b->origin = o->pos;
                b->pos = b->end = melee_center(o, dir, b->halfLen);
            }
            try_hit(b);
            b->timer -= dt;
            if (b->timer <= 0) finish(b);
            continue;
        }

        /* bala atrasada: espera; ao sair, parte de onde o dono esta agora, com o mesmo
         * angulo, e a reta e recalculada dali. Dono morto ou caido: a bala nao sai. */
        if (b->delay > 0) {
            Entity *o = shot_owner(b);
            b->delay -= dt;
            if (b->delay > 0) continue;
            if (o) {
                Vec2 dir = { cosf(b->angle), sinf(b->angle) };
                if (!is_hittable(o)) { b->alive = 0; continue; }
                b->origin = b->pos = o->pos;
                b->end = raycast_shot(&g.level, o->pos, dir, RAY_MAX_DIST);
            }
        }

        /* anda pela reta em passos curtos, testando acerto a cada um;
         * para exatamente no fim da reta (parede, ou antes dela no arremesso) */
        {
            float speed = sqrtf(b->vel.x * b->vel.x + b->vel.y * b->vel.y);
            float left = speed * dt;
            Vec2 dir = { b->vel.x / speed, b->vel.y / speed };
            while (b->alive) {
                float remaining = dist(b->pos, b->end);
                float step = left < MAX_SUBSTEP ? left : MAX_SUBSTEP;
                if (step >= remaining) {
                    b->pos = b->end;
                    if (!try_hit(b)) finish(b);
                    break;
                }
                b->pos.x += dir.x * step;
                b->pos.y += dir.y * step;
                left -= step;
                if (try_hit(b) || left <= 0) break;
            }
        }
    }
}
