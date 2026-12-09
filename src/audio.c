/* audio.c - sons e musica (miniaudio, third_party/miniaudio).
 *
 * O resto do jogo so conhece audio_play(SND_...) e audio_music(on): a miniaudio fica toda aqui.
 * Os sons sao globais: qualquer entidade toca, com o mesmo volume em qualquer lugar do mapa.
 *
 * PARA ADICIONAR UM SOM:
 *   1. acrescente o nome no enum SoundId do game.h (antes de SND_COUNT);
 *   2. acrescente uma linha na tabela SOUNDS abaixo (arquivo e volume);
 *   3. chame audio_play(SND_NOVO) onde ele deve tocar.
 *
 * VOLUME: MASTER_VOLUME (tudo), MUSIC_VOLUME (musica), SFX_VOLUME (efeitos) e o volume de
 * cada linha da tabela. Todos vao de 0 (mudo) a 1 (volume do arquivo).
 *
 * Se nao houver dispositivo de som ou faltar um arquivo, o jogo segue em silencio
 * (avisa no console) e as funcoes viram nada.
 */
#include <stdio.h>
#include "miniaudio.h"
#include "game.h"

#define MASTER_VOLUME  1.0f
#define MUSIC_VOLUME   0.5f
#define SFX_VOLUME     0.8f

#define MUSIC_FILE     "audio/access.mp3"

/* Copias de cada som que podem tocar ao mesmo tempo (o rifle atira mais rapido do que
 * o som dele acaba). Todas ocupadas: a que comecou ha mais tempo recomeca. */
#define VOICES         8

typedef struct {
    const char *file;
    float       volume;
} SoundInfo;

static const SoundInfo SOUNDS[SND_COUNT] = {
    [SND_PISTOL]    = { "audio/pistol.wav",    0.5f },
    [SND_SHOTGUN]   = { "audio/shotgun.wav",   0.6f },
    [SND_RIFLE]     = { "audio/rifle.wav",     0.2f },
    [SND_BAT_SWING] = { "audio/tacoswing.wav", 0.6f },
    [SND_BAT_HIT]   = { "audio/taco.flac",     1.0f },
    [SND_PUNCH]     = { "audio/punch.flac",    1.0f },
    [SND_EXECUTE]   = { "audio/execute.flac",  1.0f },
    [SND_DODGE]     = { "audio/esquiva.wav",   0.5f },
    [SND_THROW]     = { "audio/arremesso.mp3", 0.8f },
};

static ma_engine engine;
static int       engineOk = 0;
static ma_sound  voices[SND_COUNT][VOICES];
static int       loaded[SND_COUNT];          /* quantas copias carregaram (0 = som ausente) */
static int       nextVoice[SND_COUNT];       /* rodizio: proxima copia a usar */
static ma_sound  music;
static int       musicOk = 0, musicOn = 0;

int audio_init(void)
{
    int i, k;
    ma_uint32 decode = MA_SOUND_FLAG_DECODE;   /* decodifica uma vez na memoria: tocar e instantaneo */

    if (ma_engine_init(NULL, &engine) != MA_SUCCESS) {
        fprintf(stderr, "audio: sem dispositivo de som, o jogo segue mudo\n");
        return 0;
    }
    engineOk = 1;
    ma_engine_set_volume(&engine, MASTER_VOLUME);

    for (i = 0; i < SND_COUNT; i++) {
        if (!SOUNDS[i].file) continue;
        if (ma_sound_init_from_file(&engine, SOUNDS[i].file, decode, NULL, NULL, &voices[i][0]) != MA_SUCCESS) {
            fprintf(stderr, "audio: nao abriu %s\n", SOUNDS[i].file);
            continue;
        }
        loaded[i] = 1;
        /* as outras copias reaproveitam o audio ja decodificado da primeira */
        for (k = 1; k < VOICES; k++) {
            if (ma_sound_init_copy(&engine, &voices[i][0], 0, NULL, &voices[i][k]) != MA_SUCCESS) break;
            loaded[i]++;
        }
        for (k = 0; k < loaded[i]; k++)
            ma_sound_set_volume(&voices[i][k], SOUNDS[i].volume * SFX_VOLUME);
    }

    /* musica: lida do disco aos poucos (stream), sem carregar o arquivo inteiro */
    if (ma_sound_init_from_file(&engine, MUSIC_FILE, MA_SOUND_FLAG_STREAM, NULL, NULL, &music) == MA_SUCCESS) {
        musicOk = 1;
        ma_sound_set_looping(&music, MA_TRUE);
        ma_sound_set_volume(&music, MUSIC_VOLUME);
    } else {
        fprintf(stderr, "audio: nao abriu %s\n", MUSIC_FILE);
    }
    return 1;
}

void audio_shutdown(void)
{
    int i, k;
    if (!engineOk) return;
    if (musicOk) ma_sound_uninit(&music);
    for (i = 0; i < SND_COUNT; i++)
        for (k = loaded[i] - 1; k >= 0; k--)     /* copias antes da original */
            ma_sound_uninit(&voices[i][k]);
    ma_engine_uninit(&engine);
    engineOk = musicOk = 0;
}

void audio_play(SoundId id)
{
    ma_sound *s;
    if (!engineOk || id < 0 || id >= SND_COUNT || loaded[id] == 0) return;
    s = &voices[id][nextVoice[id]];
    nextVoice[id] = (nextVoice[id] + 1) % loaded[id];
    ma_sound_seek_to_pcm_frame(s, 0);            /* recomeca, se ainda estava tocando */
    ma_sound_start(s);
}

/* Liga (1) ou pausa (0) a musica. Ao religar, continua de onde parou. */
void audio_music(int on)
{
    on = on ? 1 : 0;
    if (!musicOk || on == musicOn) return;
    musicOn = on;
    if (on) ma_sound_start(&music);
    else    ma_sound_stop(&music);
}
