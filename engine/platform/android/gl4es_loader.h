#pragma once
#ifndef GL4ES_LOADER_H
#define GL4ES_LOADER_H

#ifdef __cplusplus
extern "C" {
#endif

// Initializes the statically linked gl4es. Must be called AFTER the EGL context is current.
// Returns 1 on success, 0 on failure (reason is written to logcat, tag "Xash-gl4es").
int GL4ES_Init( void );

// Resolves an extension function by name via eglGetProcAddress.
void *GL4ES_GetProcAddress( const char *name );

#ifdef __cplusplus
}
#endif

#endif // GL4ES_LOADER_H
