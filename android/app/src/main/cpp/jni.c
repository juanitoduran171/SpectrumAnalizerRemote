#include "local.h"
#include "scene.h"
#include "server.h"
#include <jni.h>
#include <pthread.h>
#include <string.h>

#define FN(type, name) JNIEXPORT type JNICALL Java_com_estudio_sevenphases_Native_##name

static JavaVM *vm;
static jclass owner;
static jmethodID onMessage, onConnection;
static pthread_key_t attached;

static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
static SphState state;
static SphFrame incoming;
static int fresh;

static void detach(void *unused) { (*vm)->DetachCurrentThread(vm); }

JNIEXPORT jint JNI_OnLoad(JavaVM *v, void *reserved)
{
    JNIEnv *e;
    vm = v;
    if ((*v)->GetEnv(v, (void **) &e, JNI_VERSION_1_6) != JNI_OK)
        return -1;
    jclass c = (*e)->FindClass(e, "com/estudio/sevenphases/Native");
    if (!c)
        return -1;
    owner = (*e)->NewGlobalRef(e, c);
    onMessage = (*e)->GetStaticMethodID(e, c, "onMessage", "(C[B)V");
    onConnection = (*e)->GetStaticMethodID(e, c, "onConnection", "(Ljava/lang/String;)V");
    pthread_key_create(&attached, detach);
    return onMessage && onConnection ? JNI_VERSION_1_6 : -1;
}

static JNIEnv *env(void) // hilo de red: se engancha una vez y se suelta al morir
{
    JNIEnv *e = NULL;
    if ((*vm)->GetEnv(vm, (void **) &e, JNI_VERSION_1_6) == JNI_OK)
        return e;
#ifdef __ANDROID__
    if ((*vm)->AttachCurrentThread(vm, &e, NULL) != JNI_OK)
#else
    if ((*vm)->AttachCurrentThread(vm, (void **) &e, NULL) != JNI_OK)
#endif
        return NULL;
    pthread_setspecific(attached, (void *) 1);
    return e;
}

static void message(void *context, char type, const uint8_t *data, size_t size)
{
    if (type == 'F') {
        SphFrame f;
        if (sph_parse_frame(&f, data, size))
            return;
        pthread_mutex_lock(&lock);
        incoming = f;
        fresh = 1;
        pthread_mutex_unlock(&lock);
        return;
    }
    JNIEnv *e = env();
    jbyteArray a = e ? (*e)->NewByteArray(e, (jsize) size) : NULL;
    if (!a)
        return;
    (*e)->SetByteArrayRegion(e, a, 0, (jsize) size, (const jbyte *) data);
    (*e)->CallStaticVoidMethod(e, owner, onMessage, (jchar) type, a);
    if ((*e)->ExceptionCheck(e))
        (*e)->ExceptionClear(e);
    (*e)->DeleteLocalRef(e, a);
}

static void connection(void *context, const char *ip)
{
    JNIEnv *e = env();
    if (!e)
        return;
    jstring s = ip ? (*e)->NewStringUTF(e, ip) : NULL;
    (*e)->CallStaticVoidMethod(e, owner, onConnection, s);
    if ((*e)->ExceptionCheck(e))
        (*e)->ExceptionClear(e);
    if (s)
        (*e)->DeleteLocalRef(e, s);
}

FN(jboolean, start)(JNIEnv *e, jclass c)
{
    SphCallbacks callbacks = {NULL, message, connection};
    return sph_start(callbacks) == 0;
}

FN(void, stop)(JNIEnv *e, jclass c) { sph_stop(); }

FN(void, send)(JNIEnv *e, jclass c, jbyteArray json)
{
    jbyte *p = (*e)->GetByteArrayElements(e, json, NULL);
    if (p) {
        sph_send_command((const char *) p, (size_t) (*e)->GetArrayLength(e, json));
        (*e)->ReleaseByteArrayElements(e, json, p, JNI_ABORT);
    }
}

FN(void, setState)(JNIEnv *e, jclass c, jintArray values, jintArray colors, jint bands, jdouble freqMin, jdouble freqMax)
{
    SphState s;
    (*e)->GetIntArrayRegion(e, values, 0, settingsCount, s.values);
    (*e)->GetIntArrayRegion(e, colors, 0, colorsCount, (jint *) s.colors);
    if ((*e)->ExceptionCheck(e))
        return;
    s.bands = bands;
    s.freqMin = freqMin;
    s.freqMax = freqMax;
    pthread_mutex_lock(&lock);
    state = s;
    pthread_mutex_unlock(&lock);
}

static SphState current(void)
{
    pthread_mutex_lock(&lock);
    SphState s = state;
    pthread_mutex_unlock(&lock);
    return s;
}

FN(jboolean, hasFrame)(JNIEnv *e, jclass c)
{
    pthread_mutex_lock(&lock);
    const int f = fresh;
    pthread_mutex_unlock(&lock);
    return f != 0;
}

// {x, y, ancho, alto} de la rejilla
FN(void, layout)(JNIEnv *e, jclass c, jint w, jint h, jintArray out)
{
    const SphState s = current();
    const SphLayout l = sph_layout(&s, w, h);
    const jint v[4] = {l.x, l.y, l.w, l.h};
    (*e)->SetIntArrayRegion(e, out, 0, 4, v);
}

#define CONVERT(name, call) \
    FN(jdouble, name)(JNIEnv *e, jclass c, jint w, jint h, jdouble v) \
    { \
        const SphState s = current(); \
        const SphLayout l = sph_layout(&s, w, h); \
        return call(&s, &l, v); \
    }
CONVERT(freqX, sph_freq_x)
CONVERT(xFreq, sph_x_freq)
CONVERT(levelY, sph_level_y)
CONVERT(yLevel, sph_y_level)

FN(jboolean, glInit)(JNIEnv *e, jclass c) { return sph_gl_init() == 0; }

FN(void, glDraw)(JNIEnv *e, jclass c, jint w, jint h, jint texture, jfloat scale, jboolean frozen)
{
    static SphFrame shown; // sólo la toca el hilo de GL
    pthread_mutex_lock(&lock);
    if (fresh && !frozen)
        shown = incoming;
    fresh = 0;
    const SphState s = state;
    pthread_mutex_unlock(&lock);
    const SphLayout l = sph_layout(&s, w, h);
    sph_gl_draw(&s, &l, &shown, (unsigned) texture, scale);
}

// ---------------------------------------------------------------------------
// Micrófono (local.cpp). Todo en el hilo que graba, salvo las tablas.

FN(jstring, micTables)(JNIEnv *e, jclass c) { return (*e)->NewStringUTF(e, sph_local_tables()); }
FN(void, micReset)(JNIEnv *e, jclass c) { sph_local_reset(); }

// {bandas, freqMin, freqMax}
FN(jdoubleArray, micConfigure)(JNIEnv *e, jclass c, jdouble rate, jint choice)
{
    SphState s;
    sph_local_configure(rate, choice, &s);
    const jdouble v[3] = {s.bands, s.freqMin, s.freqMax};
    jdoubleArray a = (*e)->NewDoubleArray(e, 3);
    if (a)
        (*e)->SetDoubleArrayRegion(e, a, 0, 3, v);
    return a;
}

// 16 ms de audio mono -> un cuadro
FN(void, micProcess)(JNIEnv *e, jclass c, jshortArray audio, jint samples, jfloat gain, jintArray settings)
{
    jint v[settingsCount];
    jshort in[1024];
    if (samples > 1024)
        samples = 1024;
    (*e)->GetIntArrayRegion(e, settings, 0, settingsCount, v);
    (*e)->GetShortArrayRegion(e, audio, 0, samples, in);
    if ((*e)->ExceptionCheck(e))
        return;
    SphFrame f;
    sph_local_feed(in, samples, gain);
    sph_local_tick(v, &f);
    pthread_mutex_lock(&lock);
    incoming = f;
    fresh = 1;
    pthread_mutex_unlock(&lock);
}
