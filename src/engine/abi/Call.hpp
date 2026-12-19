#pragma once

// how game functions are called through raw pointers; arm64 has a single convention
#if defined(_WIN32)
#define CORTISOL_GAME_CALL __fastcall
#else
#define CORTISOL_GAME_CALL
#endif
