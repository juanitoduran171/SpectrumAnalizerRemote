package com.estudio.sevenphases;

import android.os.Handler;
import android.os.Looper;
import android.os.SystemClock;
import java.nio.charset.StandardCharsets;
import java.util.ArrayList;
import java.util.List;
import org.json.JSONArray;
import org.json.JSONException;
import org.json.JSONObject;

/** Estado compartido con el plugin. Todo en el hilo principal. */
final class Remote implements Native.Listener {
    // Mismo orden que plugin/src/Settings.h
    static final int PEAK_ENABLE = 1, PEAK_DECAY = 2, AVRG_ENABLE = 3, AVRG_TIME = 4, AVRG_TYPE = 5, AVRG_SIZE = 6,
            HOLD_ENABLE = 7, HOLD_INFINITE = 8, HOLD_TIME = 9, HOLD_DECAY = 10, HOLD_TYPE = 11, HOLD_SIZE = 12,
            LEVEL_CEIL = 13, LEVEL_RANGE = 14, LEVEL_GRID = 15, FREQ_GRID = 16, BANDS = 17, SLOPE = 18, SETTINGS = 19;
    static final int GRID_BORDER = 3, GRID_LINE = 4, GRID_LABEL = 5, BKG_TOP = 6, BKG_BOTTOM = 7, COLORS = 8;

    interface Listener {
        void stateChanged();
        void connectionChanged();
        void notesChanged();
    }

    JSONObject tables;          // 'H': params, colors, presets
    List<String> schemes = new ArrayList<>();
    int[] values = new int[SETTINGS], colors = new int[COLORS];
    boolean keepColors, hasState;
    String peer;
    String notes = "";          // apuntes del plugin
    Listener listener;
    Mic mic; // si no es null, las órdenes van a él y no al PC

    private int bands;
    private double freqMin, freqMax;
    private final long[] edited = new long[SETTINGS + COLORS];
    private JSONObject pending;
    private final Handler main = new Handler(Looper.getMainLooper());

    @Override public void message(final char type, byte[] data) {
        if (type == 'N') {
            final String text = new String(data, StandardCharsets.UTF_8).trim();
            main.post(() -> takeNotes(text));
            return;
        }
        final JSONObject json;
        try {
            json = new JSONObject(new String(data, StandardCharsets.UTF_8));
        } catch (JSONException e) {
            return;
        }
        main.post(() -> {
            if (type == 'H') tables = json;
            else if (type == 'S') apply(json);
        });
    }

    @Override public void connection(final String ip) {
        main.post(() -> {
            peer = ip;
            if (ip != null) takeNotes(""); // las de otra pista; las de ésta llegan enseguida
            if (listener != null) listener.connectionChanged();
        });
    }

    private void takeNotes(String text) {
        if (text.equals(notes)) return;
        notes = text;
        if (listener != null) listener.notesChanged();
    }

    /** Del micrófono: sin pasar por la cola, para no llegar después de lo que mande el PC. */
    void use(JSONObject tables, JSONObject state) {
        this.tables = tables;
        apply(state);
    }

    private void apply(final JSONObject s) {
        JSONArray v = s.optJSONArray("values"), c = s.optJSONArray("colors"), n = s.optJSONArray("schemes");
        if (v == null || v.length() != SETTINGS || c == null || c.length() != COLORS) return;

        // Lo que se está tocando manda sobre los ecos atrasados del plugin; lo
        // ignorado se vuelve a aplicar al soltar.
        long now = SystemClock.uptimeMillis();
        boolean skipped = false;
        for (int i = 0; i < SETTINGS + COLORS; i++) {
            if (edited[i] != 0 && now - edited[i] < 400) skipped = true;
            else if (i < SETTINGS) values[i] = v.optInt(i);
            else colors[i - SETTINGS] = (int) c.optLong(i - SETTINGS);
        }
        values[LEVEL_RANGE] = Math.max(1, values[LEVEL_RANGE]);
        values[LEVEL_GRID] = Math.max(1, values[LEVEL_GRID]);
        bands = Math.max(0, Math.min(64, s.optInt("bands")));
        freqMin = s.optDouble("freqMin", 0);
        freqMax = s.optDouble("freqMax", 0);
        keepColors = s.optBoolean("keepColors", true);
        List<String> names = new ArrayList<>();
        for (int i = 0; n != null && i < n.length(); i++) names.add(n.optString(i));
        schemes = names;
        hasState = bands > 1 && freqMin > 0 && freqMax > freqMin;

        pending = skipped ? s : null;
        if (skipped) main.postDelayed(() -> { if (pending == s) apply(s); }, 450);
        changed();
    }

    private void changed() {
        if (hasState) Native.setState(values, colors, bands, freqMin, freqMax);
        if (listener != null) listener.stateChanged();
    }

    /** Pares clave, valor. */
    void send(Object... pairs) {
        JSONObject o = new JSONObject();
        try {
            for (int i = 0; i < pairs.length; i += 2) o.put((String) pairs[i], pairs[i + 1]);
        } catch (JSONException e) {
            return;
        }
        if (mic != null) mic.execute(o);
        else Native.send(o.toString().getBytes(StandardCharsets.UTF_8));
    }

    void setValue(int index, int value) {
        edited[index] = SystemClock.uptimeMillis();
        if (index != BANDS) values[index] = value; // ése cambia el número de bandas: espera al plugin
        send("op", "set", "i", index, "v", value);
        changed();
    }

    void setColor(int index, int color, boolean save) {
        edited[SETTINGS + index] = SystemClock.uptimeMillis();
        colors[index] = color;
        send("op", "color", "i", index, "v", color & 0xffffffffL, "save", save);
        changed();
    }
}
