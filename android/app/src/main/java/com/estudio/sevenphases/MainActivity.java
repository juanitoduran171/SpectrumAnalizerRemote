package com.estudio.sevenphases;

import android.Manifest;
import android.app.Activity;
import android.content.BroadcastReceiver;
import android.content.Context;
import android.content.Intent;
import android.content.IntentFilter;
import android.content.SharedPreferences;
import android.content.pm.PackageManager;
import android.graphics.Color;
import android.graphics.Typeface;
import android.net.wifi.WifiManager;
import android.os.BatteryManager;
import android.os.Build;
import android.os.Bundle;
import android.text.SpannableStringBuilder;
import android.text.style.ForegroundColorSpan;
import android.text.style.RelativeSizeSpan;
import android.text.style.StyleSpan;
import android.util.TypedValue;
import android.view.Choreographer;
import android.view.GestureDetector;
import android.view.Gravity;
import android.view.MotionEvent;
import android.view.View;
import android.view.WindowManager;
import android.widget.Button;
import android.widget.FrameLayout;
import android.widget.LinearLayout;
import android.widget.TextView;
import android.widget.Toast;
import java.net.Inet4Address;
import java.net.InetAddress;
import java.net.NetworkInterface;
import java.net.SocketException;
import java.util.Collections;
import java.util.Locale;
import org.json.JSONObject;

public final class MainActivity extends Activity implements Remote.Listener, Choreographer.FrameCallback {
    private final Remote remote = new Remote();
    private FrameLayout root;
    private SpectrumView spectrum;
    private SettingsPanel panel;
    private LinearLayout bar;
    private Button freeze;
    private View dim;
    private LinearLayout notice;
    private TextView status, readout, waiting, battery;
    private Button other;
    private Mic mic;
    private SharedPreferences device;
    private int batteryLevel = -1;
    private boolean plugged;
    private JSONObject shownTables;
    private WifiManager.MulticastLock multicast;
    private WifiManager.WifiLock wifi;
    private boolean running, measuring, micFailed;
    private final Runnable refresh = this::refreshNotice, listen = this::listen;
    private final BroadcastReceiver batteryReceiver = new BroadcastReceiver() {
        @Override public void onReceive(Context c, Intent i) {
            int scale = i.getIntExtra(BatteryManager.EXTRA_SCALE, 100), level = i.getIntExtra(BatteryManager.EXTRA_LEVEL, -1);
            batteryLevel = level < 0 || scale <= 0 ? -1 : Math.round(level * 100f / scale);
            plugged = i.getIntExtra(BatteryManager.EXTRA_PLUGGED, 0) != 0;
            showBattery();
        }
    };

    @Override protected void onCreate(Bundle saved) {
        super.onCreate(saved);
        device = getSharedPreferences("device", MODE_PRIVATE);
        root = new FrameLayout(this);
        root.setBackgroundColor(Color.BLACK);
        spectrum = new SpectrumView(this);
        root.addView(spectrum);

        waiting = text(16, 0xffcccccc);
        waiting.setGravity(Gravity.CENTER);
        other = new Button(this, null, android.R.attr.borderlessButtonStyle);
        other.setAllCaps(false);
        other.setTextColor(0xff4099ff);
        other.setTextSize(16);
        other.setOnClickListener(v -> useMic(remote.mic == null));
        notice = new LinearLayout(this);
        notice.setOrientation(LinearLayout.VERTICAL);
        notice.setGravity(Gravity.CENTER_HORIZONTAL);
        notice.setPadding(dp(24), dp(24), dp(24), dp(10));
        notice.setBackgroundColor(0xeb171717);
        notice.addView(waiting, new LinearLayout.LayoutParams(-2, -2)); // por defecto tomaría el ancho del botón y cortaría la IP
        LinearLayout.LayoutParams under = new LinearLayout.LayoutParams(-2, -2);
        under.topMargin = dp(10);
        notice.addView(other, under);
        dim = new View(this);
        dim.setBackgroundColor(0x80000000);
        dim.setVisibility(View.GONE);
        root.addView(dim, new FrameLayout.LayoutParams(-1, -1));
        root.addView(notice, new FrameLayout.LayoutParams(-2, -2, Gravity.CENTER));

        readout = text(16, Color.WHITE);
        readout.setTypeface(Typeface.DEFAULT_BOLD);
        readout.setPadding(dp(10), dp(4), dp(10), dp(4));
        readout.setVisibility(View.GONE);
        root.addView(readout, new FrameLayout.LayoutParams(-2, -2));

        battery = text(0, 0xffbfbfbf);
        battery.setTextSize(TypedValue.COMPLEX_UNIT_DIP, 11);
        battery.setTypeface(Typeface.DEFAULT_BOLD);
        FrameLayout.LayoutParams corner = new FrameLayout.LayoutParams(-2, dp(16));
        corner.leftMargin = dp(36);
        battery.setGravity(Gravity.CENTER_VERTICAL);
        battery.setIncludeFontPadding(false);
        root.addView(battery, corner);

        panel = new SettingsPanel(this, remote, device, this::applyDevice, this::useMic);
        panel.setVisibility(View.GONE);
        root.addView(panel);
        buildBar();
        setContentView(root);

        final GestureDetector gestures = new GestureDetector(this, new GestureDetector.SimpleOnGestureListener() {
            @Override public boolean onDown(MotionEvent e) { return true; }
            @Override public boolean onSingleTapConfirmed(MotionEvent e) { toggleBar(); return true; }
            @Override public boolean onDoubleTap(MotionEvent e) { remote.send("op", "reset"); return true; }
            @Override public void onLongPress(MotionEvent e) { measuring = true; measure(e); }
        });
        spectrum.setOnTouchListener((v, e) -> {
            gestures.onTouchEvent(e);
            if (e.getActionMasked() == MotionEvent.ACTION_UP || e.getActionMasked() == MotionEvent.ACTION_CANCEL) {
                measuring = false;
                readout.setVisibility(View.GONE);
            } else if (measuring) measure(e);
            return true;
        });
        root.addOnLayoutChangeListener((v, l, t, r, b, ol, ot, or, ob) -> {
            if (r - l != or - ol || b - t != ob - ot) root.post(this::place);
        });

        WifiManager w = (WifiManager) getApplicationContext().getSystemService(Context.WIFI_SERVICE);
        if (w != null) {
            // Sin esto muchos teléfonos descartan la pregunta "¿dónde estás?" del plugin.
            multicast = w.createMulticastLock("sevenphases");
            multicast.setReferenceCounted(false);
            wifi = w.createWifiLock(Build.VERSION.SDK_INT >= 29 ? WifiManager.WIFI_MODE_FULL_LOW_LATENCY
                    : WifiManager.WIFI_MODE_FULL_HIGH_PERF, "sevenphases");
            wifi.setReferenceCounted(false);
        }
        remote.listener = this;
        mic = new Mic(this, remote, () -> { micFailed = true; connectionChanged(); });
        applyDevice();
    }

    private void applyDevice() {
        mic.setGain(device.getInt(SettingsPanel.MIC_GAIN, SettingsPanel.GAIN));
        int flag = WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON;
        if (device.getBoolean(SettingsPanel.KEEP_AWAKE, true)) getWindow().addFlags(flag);
        else getWindow().clearFlags(flag);
        showBattery();
    }

    private void showBattery() {
        boolean show = batteryLevel >= 0 && device.getBoolean(SettingsPanel.SHOW_BATTERY, true);
        battery.setVisibility(show ? View.VISIBLE : View.GONE);
        battery.setText((plugged ? "\u26A1\uFE0E" : "") + batteryLevel + "%");
        battery.setTextColor(batteryLevel <= 20 && !plugged ? 0xffff4040
                : remote.hasState ? remote.colors[Remote.GRID_LABEL] | 0xff000000 : 0xffbfbfbf);
    }

    private int dp(float v) { return Math.round(v * getResources().getDisplayMetrics().density); }

    private TextView text(float size, int color) {
        TextView t = new TextView(this);
        t.setTextSize(size);
        t.setTextColor(color);
        return t;
    }

    private void buildBar() {
        bar = new LinearLayout(this);
        bar.setGravity(Gravity.CENTER_VERTICAL);
        bar.setBackgroundColor(0xeb171717);
        bar.setPadding(dp(6), dp(2), dp(12), dp(2));
        bar.setClickable(true);
        Button[] b = new Button[3];
        int[] titles = {R.string.settings, R.string.freeze, R.string.reset};
        for (int i = 0; i < 3; i++) {
            b[i] = new Button(this, null, android.R.attr.borderlessButtonStyle);
            b[i].setText(titles[i]);
            b[i].setAllCaps(false);
            b[i].setTextColor(0xff4099ff);
            b[i].setTextSize(16);
            b[i].setMinWidth(0);
            b[i].setMinimumWidth(0);
            bar.addView(b[i]);
        }
        b[0].setOnClickListener(v -> togglePanel());
        freeze = b[1];
        freeze.setOnClickListener(v -> {
            spectrum.frozen = !spectrum.frozen;
            freeze.setText(spectrum.frozen ? R.string.resume : R.string.freeze);
        });
        b[2].setOnClickListener(v -> remote.send("op", "reset"));
        status = text(13, 0xffbfbfbf);
        status.setPadding(dp(8), 0, 0, 0);
        status.setMaxWidth(dp(110));
        bar.addView(status);
        bar.setVisibility(View.GONE);
        root.addView(bar, new FrameLayout.LayoutParams(-2, -2));
    }

    /** En horizontal el panel va al lado; en vertical, debajo, para seguir viendo el espectro. */
    private void place() {
        int w = root.getWidth(), h = root.getHeight();
        boolean wide = w > h, open = panel.getVisibility() == View.VISIBLE;
        int pw = wide ? Math.min(dp(340), w / 2) : w, ph = wide ? h : h * 55 / 100;
        FrameLayout.LayoutParams p = new FrameLayout.LayoutParams(pw, ph);
        p.gravity = wide ? Gravity.END : Gravity.BOTTOM;
        panel.setLayoutParams(p);

        FrameLayout.LayoutParams b = new FrameLayout.LayoutParams(-2, -2);
        b.gravity = Gravity.BOTTOM | Gravity.CENTER_HORIZONTAL;
        b.bottomMargin = dp(30) + (open && !wide ? ph : 0);
        b.rightMargin = open && wide ? pw : 0;
        bar.setLayoutParams(b);
        FrameLayout.LayoutParams n = new FrameLayout.LayoutParams(-2, -2, Gravity.CENTER);
        n.rightMargin = b.rightMargin;
        n.bottomMargin = open && !wide ? ph : 0;
        notice.setLayoutParams(n);
        notice.setTranslationX(n.rightMargin / 2f);
        notice.setTranslationY(n.bottomMargin / 2f);
        bar.setTranslationX(b.rightMargin / 2f); // el margen limita el ancho; así queda centrada en lo que sobra
    }

    private void toggleBar() {
        boolean show = bar.getVisibility() != View.VISIBLE;
        bar.setVisibility(show ? View.VISIBLE : View.GONE);
        if (!show && panel.getVisibility() == View.VISIBLE) togglePanel();
    }

    private void togglePanel() {
        panel.hideKeyboard();
        panel.setVisibility(panel.getVisibility() == View.VISIBLE ? View.GONE : View.VISIBLE);
        place();
    }

    @Override public void onBackPressed() {
        if (panel.getVisibility() == View.VISIBLE) togglePanel();
        else super.onBackPressed();
    }

    private void measure(MotionEvent e) {
        float s = spectrum.scale;
        int w = (int) (spectrum.getWidth() / s), h = (int) (spectrum.getHeight() / s);
        float x = e.getX() / s, y = e.getY() / s;
        int[] r = new int[4];
        if (remote.hasState) Native.layout(w, h, r);
        if (x < r[0] || y < r[1] || x > r[0] + r[2] || y > r[1] + r[3]) {
            readout.setVisibility(View.GONE);
            return;
        }
        readout.setText(String.format(Locale.US, "%.0f Hz, %.1f dB", Native.xFreq(w, h, x), Native.yLevel(w, h, y)));
        readout.setBackgroundColor(remote.colors[Remote.GRID_LABEL]);
        readout.setTextColor(remote.colors[Remote.BKG_BOTTOM] | 0xff000000);
        readout.setVisibility(View.VISIBLE);
        readout.measure(0, 0);
        int rw = readout.getMeasuredWidth();
        readout.setTranslationX(Math.max(0, Math.min(root.getWidth() - rw, e.getX() - rw / 2f)));
        readout.setTranslationY(e.getY() < dp(100) ? e.getY() + dp(50) : e.getY() - dp(80));
    }

    // -----------------------------------------------------------------------

    @Override protected void onStart() {
        super.onStart();
        Native.listener = remote;
        running = true;
        startSource();
        registerReceiver(batteryReceiver, new IntentFilter(Intent.ACTION_BATTERY_CHANGED));
        spectrum.onResume();
        Choreographer.getInstance().postFrameCallback(this);
        refreshNotice();
    }

    /** Una sola fuente a la vez: el PC por la red o el micrófono de aquí. */
    private void startSource() {
        micFailed = false;
        if (device.getBoolean(SettingsPanel.USE_MIC, false) && !canRecord()) // le quitaron el permiso
            device.edit().putBoolean(SettingsPanel.USE_MIC, false).apply();
        remote.mic = device.getBoolean(SettingsPanel.USE_MIC, false) ? mic : null;
        if (remote.mic != null) {
            mic.start();
            return;
        }
        if (multicast != null) multicast.acquire();
        if (wifi != null) wifi.acquire();
        root.post(listen);
    }

    private void stopSource() {
        root.removeCallbacks(listen);
        mic.stop();
        Native.stop();
        if (multicast != null) multicast.release();
        if (wifi != null) wifi.release();
    }

    private void listen() {
        if (!Native.start()) root.postDelayed(listen, 1000);
    }

    private boolean canRecord() {
        return Build.VERSION.SDK_INT < 23 || checkSelfPermission(Manifest.permission.RECORD_AUDIO) == PackageManager.PERMISSION_GRANTED;
    }

    private void useMic(boolean on) {
        if (on && !canRecord()) {
            requestPermissions(new String[] {Manifest.permission.RECORD_AUDIO}, 1);
            return;
        }
        if (on == (remote.mic != null) && !micFailed) return;
        stopSource();
        device.edit().putBoolean(SettingsPanel.USE_MIC, on).apply();
        startSource();
        if (shownTables != null) panel.rebuild();
        connectionChanged();
    }

    @Override public void onRequestPermissionsResult(int code, String[] permissions, int[] results) {
        if (results.length == 0) return; // cancelado
        if (results[0] == PackageManager.PERMISSION_GRANTED) useMic(true);
        else Toast.makeText(this, R.string.mic_denied, Toast.LENGTH_LONG).show();
    }

    @Override protected void onStop() {
        running = false;
        root.removeCallbacks(refresh);
        Choreographer.getInstance().removeFrameCallback(this);
        spectrum.onPause();
        stopSource();
        unregisterReceiver(batteryReceiver);
        super.onStop();
    }

    @Override public void doFrame(long time) {
        if (!running) return;
        if (Native.hasFrame()) spectrum.requestRender();
        Choreographer.getInstance().postFrameCallback(this);
    }

    @Override public void onWindowFocusChanged(boolean focus) {
        super.onWindowFocusChanged(focus);
        if (focus) root.setSystemUiVisibility(View.SYSTEM_UI_FLAG_FULLSCREEN | View.SYSTEM_UI_FLAG_HIDE_NAVIGATION
                | View.SYSTEM_UI_FLAG_IMMERSIVE_STICKY | View.SYSTEM_UI_FLAG_LAYOUT_STABLE
                | View.SYSTEM_UI_FLAG_LAYOUT_FULLSCREEN | View.SYSTEM_UI_FLAG_LAYOUT_HIDE_NAVIGATION);
    }

    @Override public void stateChanged() {
        if (shownTables != remote.tables && remote.tables != null) {
            shownTables = remote.tables;
            panel.rebuild();
        }
        panel.refresh();
        spectrum.update(remote);
        showBattery();
        connectionChanged();
    }

    @Override public void connectionChanged() {
        String ip = ownIp();
        boolean own = remote.mic != null, on = own ? !micFailed : remote.peer != null;
        status.setText(!on ? getString(R.string.offline) : own ? getString(R.string.microphone) : remote.peer);
        dim.setVisibility(remote.hasState && !on ? View.VISIBLE : View.GONE);
        notice.setVisibility(on ? View.GONE : View.VISIBLE);
        if (on) return;
        other.setText(own ? R.string.use_pc : R.string.use_mic);
        if (own) {
            waiting.setText(R.string.mic_failed);
            return;
        }

        // Sin conexión: qué hacer y la IP en grande, encima del último espectro.
        SpannableStringBuilder t = new SpannableStringBuilder();
        add(t, getString(remote.hasState ? R.string.offline : R.string.waiting), 1.3f);
        t.append("\n\n").append(getString(ip != null ? R.string.how_to_connect : R.string.no_wifi));
        if (ip != null) {
            t.append("\n\n");
            add(t, ip, 1.9f);
        }
        waiting.setText(t);
    }

    private static void add(SpannableStringBuilder t, String s, float size) {
        int from = t.length();
        t.append(s);
        t.setSpan(new RelativeSizeSpan(size), from, t.length(), 0);
        t.setSpan(new StyleSpan(Typeface.BOLD), from, t.length(), 0);
        t.setSpan(new ForegroundColorSpan(Color.WHITE), from, t.length(), 0);
    }

    // Sin conexión, la IP puede cambiar o llegar tarde.
    private void refreshNotice() {
        if (!running) return;
        if (remote.mic == null && remote.peer == null) connectionChanged();
        root.postDelayed(refresh, 3000);
    }

    private static String ownIp() {
        String found = null;
        try {
            for (NetworkInterface n : Collections.list(NetworkInterface.getNetworkInterfaces())) {
                String name = n.getName();
                if (!n.isUp() || n.isLoopback() || name.startsWith("rmnet") || name.startsWith("tun")) continue; // datos móviles, VPN
                for (InetAddress a : Collections.list(n.getInetAddresses()))
                    if (a instanceof Inet4Address && (found == null || name.startsWith("wlan"))) found = a.getHostAddress();
            }
        } catch (SocketException e) {
            return null;
        }
        return found;
    }
}
