/* Audio vazio para os testes: eles rodam sem janela e sem placa de som. */
#include "game.h"

int  audio_init(void)          { return 0; }
void audio_shutdown(void)      { }
void audio_play(SoundId id)    { (void)id; }
void audio_music(int on)       { (void)on; }
