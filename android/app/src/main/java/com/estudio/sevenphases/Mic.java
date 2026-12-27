package com.estudio.sevenphases;

import android.annotation.SuppressLint;
import android.content.Context;
import android.content.SharedPreferences;
import android.media.AudioFormat;
import android.media.AudioManager;
import android.media.AudioRecord;
import android.media.MediaRecorder;
import android.media.audiofx.AutomaticGainControl;
import android.media.audiofx.NoiseSuppressor;
import android.os.Build;
import android.os.Handler;
import android.os.Looper;
import android.os.Process;
import java.nio.charset.StandardCharsets;
import java.util.Iterator;
import java.util.TreeSet;
import org.json.JSONArray;
import org.json.JSONException;
import org.json.JSONObject;

/** Hace de plugin dentro del dispositivo: oye el micrófono, guarda los ajustes y atiende las mismas órdenes. */
final class Mic {
    private static final int[] BANDS_PER_OCTAVE = {3, 4, 6};

    private final Context context;
    private final Remote remote;
    private final Runnable failed;
    private final SharedPreferences prefs;
    private final Handler main = new Handler(Looper.getMainLooper());

    // Hilo principal
    private final JSONObject tables;
    private JSONObject schemes;
    private final int[] colors = new int[Remote.COLORS];
    private Worker worker;

    private volatile int[] values;
    private volatile float gain = 1;

    Mic(Context context, Remote remote, Runnable failed) {
        this.context = context;
        this.remote = remote;
        this.failed = failed;
        prefs = context.getSharedPreferences("mic", Context.MODE_PRIVATE);
        tables = parse(Native.micTables());
        schemes = parse(prefs.getString("schemes", "{}"));
        values = ints(prefs.getString("values", null), Remote.SETTINGS, "defaults");
        System.arraycopy(ints(prefs.getString("colors", null), Remote.COLORS, "colorDefaults"), 0, colors, 0, Remote.COLORS);
    }

    private static JSONObject parse(String s) {
        try {
            return new JSONObject(s);
        } catch (JSONException e) {
            return new JSONObject();
        }
    }

    private static int[] ints(JSONArray a) {
        int[] v = new int[a.length()];
        for (int i = 0; i < v.length; i++) v[i] = (int) a.optLong(i); // los colores no caben en un int con signo
        return v;
    }

    /** Lo guardado o, si no hay o no cuadra, lo de fábrica. */
    private int[] ints(String saved, int count, String factory) {
        try {
            int[] v = saved == null ? new int[0] : ints(new JSONArray(saved));
            if (v.length == count) return v;
        } catch (JSONException ignored) {
        }
        return ints(tables.optJSONArray(factory));
    }

    private static JSONArray json(int[] v, boolean unsigned) {
        JSONArray a = new JSONArray();
        for (int x : v) a.put(unsigned ? x & 0xffffffffL : x);
        return a;
    }

    void setGain(int dB) { gain = (float) Math.pow(10, dB / 20.0); }

    void start() {
        if (worker != null) return;
        remote.message('H', tables.toString().getBytes(StandardCharsets.UTF_8));
        worker = new Worker();
        worker.start();
    }

    void stop() {
        if (worker == null) return;
        worker.running = false;
        try {
            worker.join();
        } catch (InterruptedException e) {
            Thread.currentThread().interrupt();
        }
        worker = null;
    }

    private void publish() {
        double[] range = worker != null ? worker.range : null;
        if (range == null) return;
        TreeSet<String> names = new TreeSet<>(String.CASE_INSENSITIVE_ORDER);
        for (JSONObject o : new JSONObject[] {tables.optJSONObject("factorySchemes"), schemes})
            for (Iterator<String> k = o.keys(); k.hasNext();) names.add(k.next());
        try {
            remote.message('S', new JSONObject().put("values", json(values, false)).put("colors", json(colors, true))
                    .put("schemes", new JSONArray(names)).put("keepColors", prefs.getBoolean("keepColors", true))
                    .put("bands", (int) range[0]).put("freqMin", range[1]).put("freqMax", range[2])
                    .toString().getBytes(StandardCharsets.UTF_8));
        } catch (JSONException ignored) {
        }
    }

    /** Las mismas órdenes que Processor::execute en el plugin. */
    void execute(JSONObject c) {
        SharedPreferences.Editor save = prefs.edit();
        int i = c.optInt("i", -1);
        switch (c.optString("op")) {
            case "set": {
                JSONObject p = tables.optJSONArray("params").optJSONObject(i);
                if (p == null) return;
                int[] v = values.clone();
                v[i] = Math.max(p.optInt("min"), Math.min(p.optInt("max"), c.optInt("v")));
                values = v;
                break;
            }
            case "color":
                if (i < 0 || i >= Remote.COLORS) return;
                colors[i] = (int) c.optLong("v") | (i >= Remote.BKG_TOP ? 0xff000000 : 0);
                break;
            case "preset": // 0 = Predeterminado
                values = i > 0 ? ints(tables.optJSONArray("presetValues").optJSONArray(i - 1))
                        : ints(prefs.getString("defaults", null), Remote.SETTINGS, "defaults");
                if (!prefs.getBoolean("keepColors", true)) setColors(tables.optJSONArray("colorDefaults"));
                break;
            case "reset":
                if (worker != null) worker.reset = true;
                return;
            case "saveDefault":
                save.putString("defaults", json(values, false).toString());
                break;
            case "keepColors":
                save.putBoolean("keepColors", c.optBoolean("v")).apply();
                break;
            case "scheme":
                scheme(c.optString("action"), c.optString("name"));
                save.putString("schemes", schemes.toString());
                break;
            default:
                return;
        }
        save.putString("values", json(values, false).toString()).putString("colors", json(colors, true).toString()).apply();
        publish();
    }

    private void setColors(JSONArray a) {
        if (a != null && a.length() == Remote.COLORS) System.arraycopy(ints(a), 0, colors, 0, Remote.COLORS);
    }

    private void scheme(String action, String name) {
        if (name.isEmpty()) return;
        switch (action) {
            case "save":
                try {
                    schemes.put(name, json(colors, true));
                } catch (JSONException ignored) {
                }
                break;
            case "delete":
                schemes.remove(name);
                break;
            case "load":
                JSONArray own = schemes.optJSONArray(name);
                setColors(own != null ? own : tables.optJSONObject("factorySchemes").optJSONArray(name));
                break;
        }
    }

    // -----------------------------------------------------------------------

    private final class Worker extends Thread {
        volatile boolean running = true, reset;
        volatile double[] range;

        Worker() { super("mic"); }

        @Override public void run() {
            Process.setThreadPriority(Process.THREAD_PRIORITY_URGENT_AUDIO);
            AudioRecord r = open();
            if (r != null) {
                try {
                    r.startRecording();
                    if (r.getRecordingState() == AudioRecord.RECORDSTATE_RECORDING) listen(r);
                } catch (IllegalStateException ignored) { // lo tiene otra app
                }
                r.release();
            }
            if (running) main.post(() -> { if (worker == this) failed.run(); });
        }

        private void listen(AudioRecord r) {
            int bpo = -1;
            short[] audio = new short[r.getSampleRate() * 16 / 1000];
            long next = 0;
            while (running) {
                int[] v = values;
                if (bpo != v[Remote.BANDS]) {
                    bpo = v[Remote.BANDS];
                    range = Native.micConfigure(r.getSampleRate(), BANDS_PER_OCTAVE[bpo]);
                    main.post(Mic.this::publish);
                }
                if (reset) {
                    reset = false;
                    Native.micReset();
                }
                int n = r.read(audio, 0, audio.length);
                if (n <= 0) return;
                // El audio llega a tirones: se reparte para que el dibujo vaya parejo. Un
                // poco más rápido que los 16 ms reales, así nunca se acumula retraso.
                long wait = next - System.nanoTime();
                if (wait > 0) {
                    try {
                        Thread.sleep(wait / 1000000, (int) (wait % 1000000));
                    } catch (InterruptedException e) {
                        return;
                    }
                }
                next = Math.max(next, System.nanoTime() - 2000000) + 15500000;
                Native.micProcess(audio, n, gain, v);
            }
        }

        /** Sin control automático de volumen ni reducción de ruido, que falsearían el espectro. */
        @SuppressLint("MissingPermission") // la pide MainActivity antes de llegar aquí
        private AudioRecord open() {
            int source = MediaRecorder.AudioSource.VOICE_RECOGNITION;
            AudioManager m = (AudioManager) context.getSystemService(Context.AUDIO_SERVICE);
            if (Build.VERSION.SDK_INT >= 24 && m != null && "true".equals(m.getProperty(AudioManager.PROPERTY_SUPPORT_AUDIO_SOURCE_UNPROCESSED)))
                source = MediaRecorder.AudioSource.UNPROCESSED;
            for (int rate : new int[] {48000, 44100}) {
                int size = AudioRecord.getMinBufferSize(rate, AudioFormat.CHANNEL_IN_MONO, AudioFormat.ENCODING_PCM_16BIT);
                if (size <= 0) continue;
                AudioRecord r;
                try {
                    r = new AudioRecord(source, rate, AudioFormat.CHANNEL_IN_MONO, AudioFormat.ENCODING_PCM_16BIT, Math.max(size, rate / 5));
                } catch (IllegalArgumentException | SecurityException e) {
                    continue;
                }
                if (r.getState() == AudioRecord.STATE_INITIALIZED) {
                    if (AutomaticGainControl.isAvailable()) off(AutomaticGainControl.create(r.getAudioSessionId()));
                    if (NoiseSuppressor.isAvailable()) off(NoiseSuppressor.create(r.getAudioSessionId()));
                    return r;
                }
                r.release();
            }
            return null;
        }

        private void off(android.media.audiofx.AudioEffect e) {
            if (e == null) return;
            try {
                e.setEnabled(false);
            } catch (IllegalStateException ignored) {
            }
        }
    }
}
