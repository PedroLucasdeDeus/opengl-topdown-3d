/* weapon.c - armas, disparos e acertos (bloco do Pedro B).
 *
 * Todo ataque comeca com uma reta: da entidade na direcao do alvo, cortada na primeira
 * parede (raycast_level). O que acontece nela depende da arma:
 *  - arma de fogo: uma bala pequena corre a reta ate a parede;
 *  - corpo a corpo (taco ou punho): um retangulo um pouco menor que o corpo aparece colado
 *    na frente da entidade e fica parado por MELEE_TIME;
 *  - arremesso: a arma corre a reta ate um pouco antes da parede e cai no chao.
 * Os tres sao "Bullet" e acertam so o lado oposto, sumindo no primeiro acerto.
 * Taco e bala matam; punho e arma arremessada atordoam. Derrubado so morre por execucao.
 */
#include <math.h>
#include <string.h>
#include "game.h"

#define RAY_MAX_DIST   60.0f
#define BULLET_SPEED   26.0f
#define THROW_SPEED    14.0f
#define THROW_MARGIN   (THROW_RADIUS + 0.1f)   /* a arma cai antes da parede, nao dentro */
#define MELEE_TIME     0.15f
#define KILL_SCORE     100

static int is_melee(WeaponType w) { return w == WEAPON_NONE || w == WEAPON_BAT; }

static float weapon_cooldown(WeaponType w)
{
    switch (w) {
    case WEAPON_BAT:     return 0.35f;
    case WEAPON_PISTOL:  return 0.25f;
    case WEAPON_SHOTGUN: return 0.80f;
    default:             return 0.30f;   /* punho */
    }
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
    return e->alive && e->state != AI_STUNNED && e->state != AI_DEAD;
}

void entity_stun(Entity *e)
{
    e->state = AI_STUNNED;
    e->stateTimer = STUN_TIME;
    e->vel.x = e->vel.y = 0;
}

void entity_kill(Entity *e)
{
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
    return who == &g.player ? PLAYER_MELEE_HALF_LEN : ENEMY_MELEE_HALF_LEN;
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
        if (who == &g.player)                                         b->owner = -1;
        else if (who >= g.enemies && who < g.enemies + g.enemyCount)  b->owner = (int)(who - g.enemies);
        else                                                          b->owner = -2; /* nao acompanha */
        b->pos = melee_center(who, dir, b->halfLen);
        b->end = b->pos;
        b->timer = MELEE_TIME;
    } else {
        if (who->ammo <= 0) return;
        b = new_bullet(fromPlayer, SHOT_BULLET, EFFECT_KILL, who->pos, dir);
        if (!b) return;
        who->ammo--;
        b->end = raycast_level(&g.level, who->pos, dir, RAY_MAX_DIST);
        b->vel.x = dir.x * BULLET_SPEED;
        b->vel.y = dir.y * BULLET_SPEED;
        make_noise(who->pos);   /* tiro faz barulho: alerta quem ouve */
    }
    who->cooldown = weapon_cooldown(who->weapon);
}

void weapon_throw(Entity *who, Vec2 target, int fromPlayer)
{
    Vec2 dir, wall;
    float len;
    Bullet *b;

    if (who->weapon == WEAPON_NONE || who->action != ACTION_NONE) return;
    dir = aim_dir(who->pos, target, who->angle);
    who->angle = atan2f(dir.y, dir.x);

    /* mesma reta do tiro; o mouse so da a direcao. Cai um pouco antes da parede. */
    wall = raycast_level(&g.level, who->pos, dir, RAY_MAX_DIST);
    len = dist(who->pos, wall) - THROW_MARGIN;
    if (len < 0) len = 0;

    b = new_bullet(fromPlayer, SHOT_THROWN, EFFECT_STUN, who->pos, dir);
    if (!b) return;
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

/* Dono da hitbox corpo a corpo (NULL = nao acompanha ninguem). */
static Entity *melee_owner(const Bullet *b)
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
    Entity *hit = find_target(b);
    if (!hit) return 0;
    if (b->effect == EFFECT_KILL) entity_kill(hit);
    else                          entity_stun(hit);
    finish(b);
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
            Entity *o = melee_owner(b);
            if (o) {
                Vec2 dir = { cosf(b->angle), sinf(b->angle) };
                if (!is_hittable(o)) { finish(b); continue; }   /* dono morreu ou caiu */
                b->origin = o->pos;
                b->pos = b->end = melee_center(o, dir, b->halfLen);
            }
            if (try_hit(b)) continue;
            b->timer -= dt;
            if (b->timer <= 0) finish(b);
            continue;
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
