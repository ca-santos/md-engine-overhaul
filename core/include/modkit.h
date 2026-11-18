// modkit.h: API para quem escreve um mod (dylib x86_64 carregada pelo libmodkit).
//
// Compile o mod com:  clang -arch x86_64 -dynamiclib -undefined dynamic_lookup -I<modkit>/include -o mods/meumod.dylib meumod.c
// Declare o alvo em hooks/hooks.tsv:   <nome_do_hook>  <endereco 0x... | nome da funcao no Ghidra>
//
// Convencao de chamada: x86-64 System V, igual a de um C normal. Metodos C++ recebem `this` como 1o argumento explicito.
#pragma once
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif

void mk_log(const char *fmt, ...) __attribute__((format(printf, 1, 2)));   // grava no log do modkit
uintptr_t mk_slide(void);                                                   // slide do executavel (0 se nao for PIE)

#ifdef __cplusplus
}
#endif

// Define a funcao SUBSTITUTA do hook <name>. O loader a encontra pelo simbolo exportado `mkhook_<name>`.
#define MK_HOOK(name, ret, args) __attribute__((visibility("default"))) ret mkhook_##name args

// Declara o ponteiro para a funcao ORIGINAL do hook <name> (trampolim); o loader o preenche antes do jogo rodar.
#define MK_ORIG(name, ret, args) __attribute__((visibility("default"))) ret (*mkhook_orig_##name) args = 0

// Chama uma funcao do jogo pelo endereco do Ghidra (valido para o executavel nao-PIE; some mk_slide() se for PIE).
#define MK_GAME_FN(var, addr, ret, args) static ret (*var) args = (ret (*) args)(uintptr_t)(addr)

// ---- command registry (implemented in libmodkit; consumed by the `mk_core` mod). Prefer the C++ macros in mk_sdk.h.
// template_cmd: name of an existing game command whose record is cloned ("test" = no arguments, "pp" = takes arguments).
// handler ABI: void *h(uint8_t *out, uint8_t *args). Returns the new index, or -1 if rejected (duplicate name / table full).
#ifdef __cplusplus
extern "C" {
#endif
int mk_register_command(const char *name, const char *help, const char *template_cmd, void *handler);
int mk_command_count(void);
int mk_command_at(int i, const char **name, const char **help, const char **template_cmd, void **handler);
// ---- plugin registry (hoi4-new-features loader): decisions made at start, for the console command mk_status. active is 0 after a failed self-test.
int nf_plugin_count(void);
int nf_plugin_at(int i, const char **id, int *active, const char **reason, int *ndylibs, int *nhooks);
#ifdef __cplusplus
}
#endif
