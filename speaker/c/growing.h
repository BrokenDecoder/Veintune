/* A file that another thread is still writing, as Media Foundation reads it. */
#ifndef BL_GROWING_H
#define BL_GROWING_H
#include <mfidl.h>
#include <stdint.h>

typedef struct Growing Growing;

/* `total` is the size the file will have, 0 when nobody knows; `mime` names what is in it. */
HRESULT bl_growing_open(const WCHAR *path, int64_t total, const WCHAR *mime, Growing **out);
IMFByteStream *bl_growing_stream(Growing *g);
/* Bytes that are there by now. */
int64_t bl_growing_size(Growing *g);
/* Whether the next `margin` bytes after the last read are there, or all there will be. */
int bl_growing_ready(Growing *g, int64_t margin);
/* Nothing more will be written. */
void bl_growing_over(Growing *g);
void bl_growing_release(Growing *g);
#endif
