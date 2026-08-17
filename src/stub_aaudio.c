/* Link-time stub for the device's libaaudio.so (see stub_c.c). */
#include "droid.h"

#include <stdint.h>

aaudio_result_t AAudio_createStreamBuilder(AAudioStreamBuilder **out)
{
   (void)out;
   return -1;
}

void AAudioStreamBuilder_setDirection(AAudioStreamBuilder *bld, int32_t dir)
{
   (void)bld;
   (void)dir;
}

void AAudioStreamBuilder_setSampleRate(AAudioStreamBuilder *bld, int32_t rate)
{
   (void)bld;
   (void)rate;
}

void AAudioStreamBuilder_setChannelCount(AAudioStreamBuilder *bld,
                                         int32_t channels)
{
   (void)bld;
   (void)channels;
}

void AAudioStreamBuilder_setFormat(AAudioStreamBuilder *bld, int32_t format)
{
   (void)bld;
   (void)format;
}

void AAudioStreamBuilder_setDataCallback(AAudioStreamBuilder *bld,
                                         AAudioStream_dataCallback cb,
                                         void *user)
{
   (void)bld;
   (void)cb;
   (void)user;
}

void AAudioStreamBuilder_setErrorCallback(AAudioStreamBuilder *bld,
                                          AAudioStream_errorCallback cb,
                                          void *user)
{
   (void)bld;
   (void)cb;
   (void)user;
}

aaudio_result_t AAudioStreamBuilder_openStream(AAudioStreamBuilder *bld,
                                               AAudioStream **out)
{
   (void)bld;
   (void)out;
   return -1;
}

aaudio_result_t AAudioStreamBuilder_delete(AAudioStreamBuilder *bld)
{
   (void)bld;
   return 0;
}

aaudio_result_t AAudioStream_requestStart(AAudioStream *stream)
{
   (void)stream;
   return -1;
}

aaudio_result_t AAudioStream_requestStop(AAudioStream *stream)
{
   (void)stream;
   return 0;
}

aaudio_result_t AAudioStream_close(AAudioStream *stream)
{
   (void)stream;
   return 0;
}

int32_t AAudioStream_getSampleRate(AAudioStream *stream)
{
   (void)stream;
   return 0;
}

int32_t AAudioStream_getFormat(AAudioStream *stream)
{
   (void)stream;
   return 0;
}

int32_t AAudioStream_getChannelCount(AAudioStream *stream)
{
   (void)stream;
   return 0;
}
