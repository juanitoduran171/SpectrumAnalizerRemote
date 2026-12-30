package com.estudio.sevenphases;

/** Puente con server.c y scene.c. Las medidas van en dp, no en píxeles. */
final class Native {
    interface Listener {
        void message(char type, byte[] data);
        void connection(String ip); // null = desconectado
    }

    static volatile Listener listener;

    static { System.loadLibrary("sevenphases"); }

    static native boolean start();
    static native void stop();
    static native void send(byte[] json);
    static native void setState(int[] values, int[] colors, int bands, double freqMin, double freqMax);
    static native boolean hasFrame();
    static native void layout(int w, int h, int[] xywh);
    static native double freqX(int w, int h, double freq);
    static native double xFreq(int w, int h, double x);
    static native double levelY(int w, int h, double level);
    static native double yLevel(int w, int h, double y);
    static native boolean glInit();
    static native void glDraw(int w, int h, int texture, float scale, boolean frozen);

    // Micrófono (local.cpp)
    static native String micTables();
    static native double[] micConfigure(double rate, int bandsPerOctaveChoice);
    static native void micReset();
    static native void micProcess(short[] audio, int samples, float gain, int[] values);

    // Llegan en el hilo de red.
    static void onMessage(char type, byte[] data) {
        Listener l = listener;
        if (l != null) l.message(type, data);
    }

    static void onConnection(String ip) {
        Listener l = listener;
        if (l != null) l.connection(ip);
    }

    private Native() {}
}
