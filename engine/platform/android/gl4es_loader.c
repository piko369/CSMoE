/*
gl4es_loader.c - gl4es (GL 1.x/2.x -> GLES2) bootstrap for the Android backend
Used only when built with -DXASH_GL4ES. gl4es is linked statically (libgl4es.a).
*/
#ifdef XASH_GL4ES

#include <stdlib.h>
#include <android/log.h>
#include <EGL/egl.h>
#include "gl4es_loader.h"

#define TAG "Xash-gl4es"
#define LOGI( ... ) __android_log_print( ANDROID_LOG_INFO, TAG, __VA_ARGS__ )

// provided by gl4es (documented in gl4es COMPILE.md)
extern void initialize_gl4es( void );

static int g_initialized = 0;

int GL4ES_Init( void )
{
	if( g_initialized )
		return 1;

	// the ES2 backend is the default of the gl4es build (-DDEFAULT_ES=2); keep it explicit
	setenv( "LIBGL_ES", "2", 0 );

	initialize_gl4es( );
	g_initialized = 1;
	LOGI( "gl4es initialized" );
	return 1;
}

void *GL4ES_GetProcAddress( const char *name )
{
	// with GL_STATIC the engine calls gl* directly; this is only a fallback for extensions
	return (void *)eglGetProcAddress( name );
}

#endif // XASH_GL4ES
