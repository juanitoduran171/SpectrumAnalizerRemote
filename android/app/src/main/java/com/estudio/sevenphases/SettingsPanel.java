package com.estudio.sevenphases;

import android.app.Activity;
import android.app.AlertDialog;
import android.content.Context;
import android.content.SharedPreferences;
import android.content.res.ColorStateList;
import android.graphics.Color;
import android.graphics.drawable.GradientDrawable;
import android.text.InputType;
import android.view.Gravity;
import android.view.View;
import android.view.inputmethod.EditorInfo;
import android.view.inputmethod.InputMethodManager;
import android.widget.Button;
import android.widget.CompoundButton;
import android.widget.EditText;
import android.widget.LinearLayout;
import android.widget.ScrollView;
import android.widget.SeekBar;
import android.widget.Switch;
import android.widget.TextView;
import java.util.ArrayList;
import java.util.List;
import java.util.Locale;
import org.json.JSONArray;
import org.json.JSONObject;

/** Mismas pestañas y ajustes que la app del iPad, armados con las tablas del plugin. */
final class SettingsPanel extends LinearLayout {
    private static final int ACCENT = 0xff4099ff, BUTTON = 0xff2e2e2e;
    private static final String[] GROUPS = {"Input", "Level", "Peak", "Peak Hold", "Average"};

    // Preferencias de este dispositivo, no del plugin
    static final String KEEP_AWAKE = "keepAwakeMode", SHOW_BATTERY = "showBattery", AUTO_MIC = "autoMic", WAKE = "wakeOnConnect", MIC_GAIN = "micGain";
    static final int GAIN = 20, MAX_GAIN = 60; // dB
    static final int AWAKE_ALWAYS = 0, AWAKE_CONNECTED = 1, AWAKE_NEVER = 2;

    private final Remote remote;
    private final SharedPreferences device;
    private final Runnable deviceChanged;
    private final MicActions mic;
    private final Button[] tabs = new Button[3];
    private final LinearLayout[] pages = new LinearLayout[3];
    private final ScrollView[] scrolls = new ScrollView[3];
    private final List<Row> rows = new ArrayList<>();
    private final List<Button> wells = new ArrayList<>();
    private final SeekBar[] mix = new SeekBar[4];
    private final TextView[] mixText = new TextView[4];
    private Switch keep, autoMic;
    private Button micButton;
    private EditText schemeName;
    private LinearLayout schemeList;
    private List<String> shownSchemes;
    private int well;
    private boolean updating;

    interface MicActions {
        void auto(boolean on); // tocó el interruptor
        void toggle();         // tocó el botón
    }

    SettingsPanel(Activity a, Remote remote, SharedPreferences device, Runnable deviceChanged, MicActions mic) {
        super(a);
        this.mic = mic;
        this.device = device;
        this.deviceChanged = deviceChanged;
        this.remote = remote;
        setOrientation(VERTICAL);
        setBackgroundColor(0xf5171717);
        setClickable(true); // que los toques no pasen al analizador
        LinearLayout bar = horizontal();
        bar.setPadding(dp(12), dp(8), dp(12), dp(4));
        String[] names = {text(R.string.presets), text(R.string.settings), text(R.string.colors)};
        for (int i = 0; i < 3; i++) {
            final int tab = i;
            tabs[i] = button(names[i], v -> select(tab));
            bar.addView(tabs[i], weight(1, 40, i > 0 ? 6 : 0));
            scrolls[i] = new ScrollView(a);
            pages[i] = new LinearLayout(a);
            pages[i].setOrientation(VERTICAL);
            pages[i].setPadding(dp(16), dp(4), dp(16), dp(20));
            scrolls[i].addView(pages[i]);
        }
        addView(bar);
        for (ScrollView s : scrolls) addView(s, new LayoutParams(LayoutParams.MATCH_PARENT, 0, 1));
        select(1);
    }

    private String text(int id) { return getContext().getString(id); }

    /** Lo que no tenga traducción (nombres de presets, unidades) queda igual. */
    private String translate(String english) {
        for (String pair : getResources().getStringArray(R.array.labels))
            if (pair.startsWith(english + "=")) return pair.substring(english.length() + 1);
        return english;
    }

    private int dp(float v) { return Math.round(v * getResources().getDisplayMetrics().density); }

    private LayoutParams weight(float w, int height, int left) {
        LayoutParams p = new LayoutParams(0, dp(height), w);
        p.leftMargin = dp(left);
        return p;
    }

    private LinearLayout horizontal() {
        LinearLayout l = new LinearLayout(getContext());
        l.setGravity(Gravity.CENTER_VERTICAL);
        return l;
    }

    private static void paint(View v, int color, int border) {
        GradientDrawable d = new GradientDrawable();
        float density = v.getResources().getDisplayMetrics().density;
        d.setColor(color);
        d.setCornerRadius(6 * density);
        if (border != 0) d.setStroke(Math.round(3 * density), border);
        v.setBackground(d);
    }

    private Button button(String title, OnClickListener action) {
        Button b = new Button(getContext());
        b.setText(title);
        b.setAllCaps(false);
        b.setSingleLine();
        b.setTextColor(Color.WHITE);
        b.setTextSize(15);
        b.setPadding(dp(4), 0, dp(4), 0);
        b.setMinWidth(0);
        b.setMinimumWidth(0);
        b.setMinHeight(0);
        b.setMinimumHeight(0);
        b.setStateListAnimator(null);
        paint(b, BUTTON, 0);
        b.setOnClickListener(action);
        return b;
    }

    private void addButton(LinearLayout page, String title, OnClickListener action) {
        LayoutParams p = new LayoutParams(LayoutParams.MATCH_PARENT, dp(44));
        p.topMargin = dp(8);
        page.addView(button(title, action), p);
    }

    private TextView label(String text, int color, float size) {
        TextView t = new TextView(getContext());
        t.setText(text);
        t.setTextColor(color);
        t.setTextSize(size);
        return t;
    }

    private void header(LinearLayout page, String text) {
        TextView t = label(text.toUpperCase(Locale.getDefault()), 0xff8c8c8c, 13);
        t.setPadding(0, dp(16), 0, dp(4));
        page.addView(t);
    }

    private void select(int tab) {
        hideKeyboard();
        for (int i = 0; i < 3; i++) {
            scrolls[i].setVisibility(i == tab ? VISIBLE : GONE);
            paint(tabs[i], i == tab ? ACCENT : BUTTON, 0);
        }
    }

    void hideKeyboard() {
        InputMethodManager m = (InputMethodManager) getContext().getSystemService(Context.INPUT_METHOD_SERVICE);
        if (m != null) m.hideSoftInputFromWindow(getWindowToken(), 0);
        if (schemeName != null) schemeName.clearFocus();
    }

    // -----------------------------------------------------------------------

    /** Un ajuste; el tipo de control sale de su unidad. */
    private final class Row {
        final int index, min, step;
        final String unit;
        final LinearLayout view = new LinearLayout(getContext());
        Switch toggle;
        Button[] choices;
        SeekBar slider;
        TextView text;
        final List<View> controls = new ArrayList<>();

        Row(JSONObject t, int index) {
            this.index = index;
            unit = t.optString("unit");
            min = t.optInt("min");
            step = Math.max(1, t.optInt("step", 1));
            final int steps = (t.optInt("max") - min) / step;
            view.setOrientation(VERTICAL);
            view.setPadding(0, dp(6), 0, dp(6));

            LinearLayout top = horizontal();
            top.addView(label(translate(t.optString("label")), Color.WHITE, 15), new LayoutParams(0, LayoutParams.WRAP_CONTENT, 1));
            view.addView(top);
            if (unit.equals("bool")) {
                toggle = new Switch(getContext());
                toggle.setOnCheckedChangeListener((CompoundButton b, boolean on) -> emit(on ? 1 : 0));
                top.addView(toggle);
                controls.add(toggle);
            } else if (unit.contains(", ")) {
                String[] names = unit.split(", ");
                choices = new Button[names.length];
                LinearLayout line = horizontal();
                line.setPadding(0, dp(6), 0, 0);
                for (int i = 0; i < names.length; i++) {
                    final int v = i;
                    choices[i] = button(translate(names[i]), x -> emit(v));
                    choices[i].setTextSize(13);
                    line.addView(choices[i], weight(1, 36, i > 0 ? 4 : 0));
                    controls.add(choices[i]);
                }
                view.addView(line);
            } else {
                text = label("", 0xffbfbfbf, 15);
                top.addView(text);
                LinearLayout line = horizontal();
                Button less = button("−", x -> emit(remote.values[index] - step)), more = button("+", x -> emit(remote.values[index] + step));
                slider = new SeekBar(getContext());
                slider.setMax(steps);
                slider.setOnSeekBarChangeListener(new Drag() {
                    @Override public void onProgressChanged(SeekBar s, int p, boolean user) { if (user) emit(min + p * step); }
                });
                line.addView(slider, weight(1, 40, 0));
                line.addView(less, new LayoutParams(dp(42), dp(34)));
                LayoutParams p = new LayoutParams(dp(42), dp(34));
                p.leftMargin = dp(4);
                line.addView(more, p);
                view.addView(line);
                controls.add(slider);
                controls.add(less);
                controls.add(more);
                max = min + steps * step;
            }
        }

        int max = Integer.MAX_VALUE;

        void emit(int v) {
            v = Math.max(min, Math.min(max, v));
            if (!updating && v != remote.values[index]) remote.setValue(index, v);
        }

        void show(int v, boolean on) {
            if (toggle != null) toggle.setChecked(v != 0);
            for (int i = 0; choices != null && i < choices.length; i++) paint(choices[i], i == v ? ACCENT : BUTTON, 0);
            if (slider != null) {
                slider.setProgress((v - min) / step);
                text.setText(index == Remote.SLOPE ? String.format(Locale.US, "%.1f %s", .5 * v, unit)
                        : unit.equals("s") ? String.format(Locale.US, "%.1f s", .001 * v) : v + " " + unit);
            }
            for (View c : controls) c.setEnabled(on);
            view.setAlpha(on ? 1 : .4f);
        }
    }

    private abstract static class Drag implements SeekBar.OnSeekBarChangeListener {
        @Override public void onStartTrackingTouch(SeekBar s) {}
        @Override public void onStopTrackingTouch(SeekBar s) {}
    }

    private Switch addSwitch(String title, boolean on, CompoundButton.OnCheckedChangeListener changed) {
        LinearLayout line = horizontal();
        line.setPadding(0, dp(6), 0, dp(6));
        line.addView(label(title, Color.WHITE, 15), new LayoutParams(0, LayoutParams.WRAP_CONTENT, 1));
        Switch s = new Switch(getContext());
        s.setChecked(on);
        s.setOnCheckedChangeListener(changed);
        line.addView(s);
        pages[1].addView(line);
        return s;
    }

    private void awakeRow() {
        TextView title = label(text(R.string.keep_awake), Color.WHITE, 15);
        title.setPadding(0, dp(6), 0, dp(6));
        pages[1].addView(title);
        LinearLayout line = horizontal();
        int[] names = {R.string.always, R.string.connected_only, R.string.no};
        final Button[] choices = new Button[3];
        for (int i = 0; i < 3; i++) {
            final int mode = i;
            choices[i] = button(text(names[i]), v -> {
                device.edit().putInt(KEEP_AWAKE, mode).apply();
                for (int k = 0; k < 3; k++) paint(choices[k], k == mode ? ACCENT : BUTTON, 0);
                deviceChanged.run();
            });
            choices[i].setTextSize(13);
            paint(choices[i], i == device.getInt(KEEP_AWAKE, AWAKE_ALWAYS) ? ACCENT : BUTTON, 0);
            line.addView(choices[i], weight(1, 36, i > 0 ? 4 : 0));
        }
        pages[1].addView(line);
    }

    /** El micrófono sólo se usa sin conexión. */
    private void micRows() {
        autoMic = addSwitch(text(R.string.auto_mic), device.getBoolean(AUTO_MIC, false), (b, on) -> { if (!updating) mic.auto(on); });
        micButton = button("", v -> mic.toggle());
        pages[1].addView(micButton, new LayoutParams(LayoutParams.MATCH_PARENT, dp(40)));
        refreshMic();
        if (remote.mic == null) return;

        LinearLayout line;
        line = horizontal();
        line.setPadding(0, dp(12), 0, 0);
        line.addView(label(text(R.string.mic_gain), Color.WHITE, 15), new LayoutParams(0, LayoutParams.WRAP_CONTENT, 1));
        final TextView value = label("", 0xffbfbfbf, 15);
        line.addView(value);
        pages[1].addView(line);
        SeekBar gain = new SeekBar(getContext());
        gain.setMax(MAX_GAIN);
        gain.setOnSeekBarChangeListener(new Drag() {
            @Override public void onProgressChanged(SeekBar s, int p, boolean user) {
                value.setText(String.format(Locale.US, "+%d dB", p));
                if (!user) return;
                device.edit().putInt(MIC_GAIN, p).apply();
                deviceChanged.run();
            }
        });
        gain.setProgress(device.getInt(MIC_GAIN, GAIN));
        pages[1].addView(gain, new LayoutParams(LayoutParams.MATCH_PARENT, dp(40)));
    }

    void refreshMic() {
        if (micButton == null) return;
        boolean was = updating;
        updating = true;
        autoMic.setChecked(device.getBoolean(AUTO_MIC, false));
        updating = was;
        micButton.setText(remote.mic != null ? R.string.mic_off : R.string.use_mic);
        micButton.setEnabled(remote.peer == null);
        micButton.setAlpha(remote.peer == null ? 1 : .4f);
    }

    void rebuild() {
        for (LinearLayout p : pages) p.removeAllViews();
        rows.clear();
        wells.clear();
        shownSchemes = null;
        header(pages[1], text(R.string.this_device));
        micRows();
        awakeRow();
        addSwitch(text(R.string.wake), device.getBoolean(WAKE, false), (b, on) -> device.edit().putBoolean(WAKE, on).apply());
        addSwitch(text(R.string.show_battery), device.getBoolean(SHOW_BATTERY, true), (b, on) -> {
            device.edit().putBoolean(SHOW_BATTERY, on).apply();
            deviceChanged.run();
        });
        if (remote.tables == null) return; // todavía no ha habido con quién hablar
        JSONArray presets = remote.tables.optJSONArray("presets"), params = remote.tables.optJSONArray("params"), colors = remote.tables.optJSONArray("colors");

        for (int i = 0; presets != null && i <= presets.length(); i++) {
            final int preset = i;
            addButton(pages[0], i == 0 ? text(R.string.default_preset) : presets.optString(i - 1), v -> remote.send("op", "preset", "i", preset));
        }
        LinearLayout line = horizontal();
        line.setPadding(0, dp(14), 0, 0);
        line.addView(label(text(R.string.keep_colors), Color.WHITE, 15), new LayoutParams(0, LayoutParams.WRAP_CONTENT, 1));
        keep = new Switch(getContext());
        keep.setOnCheckedChangeListener((b, on) -> { if (!updating) remote.send("op", "keepColors", "v", on); });
        line.addView(keep);
        pages[0].addView(line);

        for (String group : GROUPS) {
            header(pages[1], translate(group));
            for (int i = 0; params != null && i < params.length() && i < Remote.SETTINGS; i++) {
                JSONObject t = params.optJSONObject(i);
                if (t == null || !group.equals(t.optString("group"))) continue;
                if (i == 0 && remote.mic != null) continue; // el micrófono es mono: no hay canal que elegir
                Row r = new Row(t, i);
                rows.add(r);
                pages[1].addView(r.view);
            }
        }
        addButton(pages[1], text(R.string.save_default), v -> remote.send("op", "saveDefault"));

        LinearLayout pair = null;
        for (int i = 0; colors != null && i < colors.length() && i < Remote.COLORS; i++) {
            final int w = i;
            if (i % 2 == 0) {
                pair = horizontal();
                pair.setPadding(0, dp(8), 0, 0);
                pages[2].addView(pair);
            }
            Button b = button(translate(colors.optString(i)), v -> { well = w; refresh(); });
            pair.addView(b, weight(1, 42, i % 2 == 0 ? 0 : 8));
            wells.add(b);
        }
        String[] parts = {"R", "G", "B", text(R.string.opacity)};
        for (int i = 0; i < 4; i++) {
            LinearLayout l = horizontal();
            l.addView(label(parts[i], Color.WHITE, 14), new LayoutParams(dp(58), LayoutParams.WRAP_CONTENT));
            mix[i] = new SeekBar(getContext());
            mix[i].setMax(i == 3 ? 100 : 255);
            mix[i].setOnSeekBarChangeListener(new Drag() {
                @Override public void onProgressChanged(SeekBar s, int p, boolean user) { if (user) mixed(false); }
                @Override public void onStopTrackingTouch(SeekBar s) { mixed(true); }
            });
            l.addView(mix[i], weight(1, 42, 0));
            mixText[i] = label("", 0xffbfbfbf, 14);
            mixText[i].setGravity(Gravity.END);
            l.addView(mixText[i], new LayoutParams(dp(44), LayoutParams.WRAP_CONTENT));
            pages[2].addView(l);
        }
        header(pages[2], text(R.string.color_scheme));
        line = horizontal();
        schemeName = new EditText(getContext());
        schemeName.setSingleLine();
        schemeName.setInputType(InputType.TYPE_CLASS_TEXT);
        schemeName.setImeOptions(EditorInfo.IME_ACTION_DONE | EditorInfo.IME_FLAG_NO_EXTRACT_UI);
        schemeName.setTextColor(Color.WHITE);
        schemeName.setBackgroundTintList(ColorStateList.valueOf(ACCENT));
        line.addView(schemeName, weight(1, 46, 0));
        line.addView(button(text(R.string.save), v -> scheme("save", text(R.string.replace_q))), new LayoutParams(dp(78), dp(40)));
        LayoutParams gap = new LayoutParams(dp(70), dp(40));
        gap.leftMargin = dp(6);
        line.addView(button(text(R.string.delete), v -> scheme("delete", text(R.string.delete_q))), gap);
        pages[2].addView(line);
        schemeList = new LinearLayout(getContext());
        schemeList.setOrientation(VERTICAL);
        pages[2].addView(schemeList);
        refresh();
    }

    void refresh() {
        refreshMic();
        if (!remote.hasState || rows.isEmpty()) return;
        updating = true;
        int[] v = remote.values;
        for (Row r : rows) {
            boolean on = true;
            switch (r.index) { // sa::settings::depended
                case Remote.PEAK_DECAY: on = v[Remote.PEAK_ENABLE] != 0; break;
                case Remote.AVRG_TIME: case Remote.AVRG_TYPE: case Remote.AVRG_SIZE: case Remote.SLOPE: on = v[Remote.AVRG_ENABLE] != 0; break;
                case Remote.HOLD_INFINITE: case Remote.HOLD_TYPE: case Remote.HOLD_SIZE: on = v[Remote.HOLD_ENABLE] != 0; break;
                case Remote.HOLD_TIME: case Remote.HOLD_DECAY: on = v[Remote.HOLD_ENABLE] != 0 && v[Remote.HOLD_INFINITE] == 0; break;
            }
            r.show(v[r.index], on);
        }
        keep.setChecked(remote.keepColors);
        for (int i = 0; i < wells.size(); i++) {
            int c = remote.colors[i];
            boolean light = Color.red(c) * .3 + Color.green(c) * .59 + Color.blue(c) * .11 > 140;
            paint(wells.get(i), c | 0xff000000, i == well ? ACCENT : 0);
            wells.get(i).setTextColor(light ? Color.BLACK : Color.WHITE);
        }
        int c = remote.colors[well];
        int[] part = {Color.red(c), Color.green(c), Color.blue(c), Math.round(Color.alpha(c) / 2.55f)};
        for (int i = 0; i < 4; i++) {
            mix[i].setProgress(part[i]);
            mixText[i].setText(i == 3 ? part[i] + "%" : Integer.toString(part[i]));
        }
        mix[3].setEnabled(well < Remote.BKG_TOP);
        updating = false;

        if (!remote.schemes.equals(shownSchemes)) {
            shownSchemes = remote.schemes;
            schemeList.removeAllViews();
            for (final String name : shownSchemes)
                addButton(schemeList, name, x -> {
                    schemeName.setText(name);
                    remote.send("op", "scheme", "action", "load", "name", name);
                });
        }
    }

    private void mixed(boolean save) {
        int c = Color.argb(well >= Remote.BKG_TOP ? 255 : Math.round(mix[3].getProgress() * 2.55f),
                mix[0].getProgress(), mix[1].getProgress(), mix[2].getProgress());
        remote.setColor(well, c, save);
    }

    private void scheme(final String action, String question) {
        final String name = schemeName.getText().toString().trim();
        hideKeyboard();
        if (name.isEmpty()) return;
        final Runnable go = () -> remote.send("op", "scheme", "action", action, "name", name);
        if (!remote.schemes.contains(name)) {
            if (action.equals("save")) go.run();
            return;
        }
        new AlertDialog.Builder(getContext()).setTitle(name).setMessage(question)
                .setNegativeButton(R.string.no, null).setPositiveButton(R.string.yes, (d, w) -> go.run()).show();
    }
}
