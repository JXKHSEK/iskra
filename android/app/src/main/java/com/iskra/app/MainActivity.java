package com.iskra.app;

import android.app.Activity;
import android.app.AlertDialog;
import android.content.DialogInterface;
import android.content.Intent;
import android.content.SharedPreferences;
import android.graphics.Color;
import android.graphics.Typeface;
import android.net.Uri;
import android.os.Bundle;
import android.text.InputType;
import android.util.Log;
import android.view.Gravity;
import android.view.MotionEvent;
import android.view.Surface;
import android.view.SurfaceHolder;
import android.view.SurfaceView;
import android.view.View;
import android.view.ViewGroup;
import android.widget.Button;
import android.widget.EditText;
import android.widget.FrameLayout;
import android.widget.HorizontalScrollView;
import android.widget.LinearLayout;
import android.widget.ScrollView;
import android.widget.TextView;
import android.widget.Toast;

import java.io.BufferedReader;
import java.io.File;
import java.io.FileInputStream;
import java.io.FileOutputStream;
import java.io.InputStream;
import java.io.InputStreamReader;
import java.io.PrintWriter;
import java.io.StringWriter;

public class MainActivity extends Activity implements View.OnClickListener,
        DialogInterface.OnClickListener {
    private static final String TAG = "Iskra";
    private static String loadError = null;

    static {
        try {
            System.loadLibrary("iskra");
        } catch (Throwable t) {
            loadError = t.toString();
        }
    }

    public native String nativeRun(String source, String name, String cacheDir);
    public native void nativeSurface(Surface surface, int width, int height);
    public native void nativeSurfaceDestroyed();
    public native void nativeResize(int width, int height);
    public native void nativeTouch(int x, int y, int down);
    public native void nativeStop();

    private static final String PREFS = "iskra";
    private static final String KEY_SOURCE = "source";
    private static final String CRASH_FILE = "crash.txt";
    private static final int PICK_FILE = 1001;

    private static final int BTN_RUN = 1;
    private static final int BTN_OPEN = 2;
    private static final int BTN_SAVE = 3;
    private static final int BTN_EXAMPLES = 4;
    private static final int BTN_SHARE = 5;
    private static final int BTN_CLEAR = 6;

    private static final String SAMPLE =
        "# Iskra на Android\n" +
        "fn fib(n):\n" +
        "    if n < 2:\n" +
        "        return n\n" +
        "    return fib(n - 1) + fib(n - 2)\n" +
        "\n" +
        "for i in range(10):\n" +
        "    print(\"fib(\" + str(i) + \") =\", fib(i))\n" +
        "\n" +
        "let xs = [1, 2, 3, 4, 5]\n" +
        "print(\"sum:\", sum(xs))\n" +
        "print(\"upper:\", upper(\"iskra\"))\n";

    private static final String[] EXAMPLE_NAMES = {
        "Приветствие", "Числа Фибоначчи", "Списки и строки", "Файлы",
        "Музыка", "Модули", "Rust", "Lua", "Графики SVG", "Крипто и bigint",
        "Графика raylib"
    };

    private static final String[] EXAMPLE_SOURCES = {
        "# Привет, Iskra!\nprint(\"Привет из Iskra на Android!\")\n",
        "# Числа Фибоначчи\nfn fib(n):\n    if n < 2:\n        return n\n    return fib(n - 1) + fib(n - 2)\n\nfor i in range(12):\n    print(\"fib(\" + str(i) + \") =\", fib(i))\n",
        "# Списки и строки\nlet xs = [3, 1, 4, 1, 5, 9, 2, 6]\nprint(\"исходный:\", xs)\nprint(\"сумма:\", sum(xs))\nprint(\"уникальные:\", unique(xs))\nprint(\"верхний регистр:\", upper(\"iskra\"))\nprint(\"части:\", split(\"a,b,c\", \",\"))\n",
        "# Файлы\nwrite_file(\"note.txt\", \"привет из Iskra\")\nprint(\"есть файл:\", file_exists(\"note.txt\"))\nprint(\"размер:\", file_size(\"note.txt\"))\nprint(\"содержимое:\", read_file(\"note.txt\"))\n",
        "# Музыка (music.wav лежит в кэше приложения)\nprint(\"играю:\", music.play(\"music.wav\", true))\nsleep(1.5)\nprint(\"играет:\", music.playing())\nmusic.volume(0.4)\nsleep(1.0)\nmusic.stop()\nprint(\"готово\")\n",
        "# Стандартные модули (встроены в интерпретатор)\nimport strings\nimport mathx\nimport json\n\nprint(strings.capitalize(\"iskra\"))\nprint(\"факториал 6:\", mathx.factorial(6))\nprint(\"простое 97:\", mathx.is_prime(97))\nprint(json.encode({\"ok\": true, \"name\": \"Iskra\"}))\n",
        "# Rust-функции\nprint(\"Rust\", rust.version())\nprint(\"base64:\", rust.base64_encode(\"Iskra\"))\nprint(\"gcd:\", rust.gcd(54, 24))\nprint(\"reverse:\", rust.reverse(\"Iskra\"))\n\nlet xs = [3, 1, 2]\nrust.sort_i64(xs)\nprint(\"sorted:\", xs)\n",
        "# Lua 5.4 внутри Iskra\nprint(lua.version())\nlua.run(\"function greet(name) return 'Привет, ' .. name end\")\nprint(lua.call(\"greet\", [\"Iskra\"]))\nprint(\"2^10 =\", lua.eval(\"2 ^ 10\"))\nprint(\"таблица:\", lua.eval(\"{3, 1, 2}\"))\n",
        "# SVG-графики без библиотек\nimport svg\n\nlet chart = svg.bar_title([3, 7, 2, 9, 5], \"Продажи\", 640, 360)\nwrite_file(\"chart.svg\", chart)\nprint(\"SVG байт:\", len(chart))\nprint(\"есть svg:\", contains(chart, \"<svg\"))\nprint(\"спарклайн:\", len(svg.sparkline([1, 2, 3, 2, 5], 160, 50)))\nwrite_file(\"chart.svg\", svg.line_title([1, 4, 2, 8, 5], \"Тренд\", 640, 360))\nprint(\"готово: chart.svg\")\n",
        "# Крипто и большие числа\nimport crypto\nimport bigint\n\nprint(\"sha256:\", crypto.sha256_hex(\"Iskra\"))\nprint(\"hmac:\", len(crypto.hmac_sha256_hex(\"key\", \"message\")))\nprint(\"2^128:\", bigint.pow(\"2\", 128))\nprint(\"100! знаков:\", len(bigint.factorial(100)))\nprint(\"7^560 mod 561:\", bigint.powmod(\"7\", 560, \"561\"))\n",
        "# Графика raylib: настоящий OpenGL ES на SurfaceView\n# Кнопка «Назад» останавливает цикл.\ngfx.init(800, 600)\n\nwhile not gfx.should_close():\n    gfx.begin()\n    gfx.clear(18, 20, 26)\n    let t = gfx.time()\n    let cx = gfx.width() / 2\n    let cy = gfx.height() / 2\n    for i in range(24):\n        let a = t * 1.4 + i * 0.2618\n        let x = cx + cos(a) * 150\n        let y = cy + sin(a) * 150\n        gfx.circle(x, y, 26, gfx.color(255, 120, 40))\n    gfx.circle_lines(cx, cy, 190, gfx.color(0, 228, 180))\n    gfx.text(\"ISKRA + RAYLIB\", 24, 24, 28, gfx.color(0, 228, 180))\n    gfx.text(\"tap x: \" + str(gfx.mouse_x()), 24, 70, 20, gfx.color(210, 214, 225))\n    gfx.text(\"fps: \" + str(gfx.fps()), 24, 100, 20, gfx.color(210, 214, 225))\n    gfx.draw_fps(24, 130)\n    gfx.end()\n\ngfx.close()\nprint(\"графика завершена\")\n"
    };

    private EditText editor;
    private TextView output;
    private TextView status;
    private Button runButton;
    private SharedPreferences prefs;
    private FrameLayout frame;
    private SurfaceView gfxView;
    private Surface gfxSurface;
    private int gfxSurfaceWidth;
    private int gfxSurfaceHeight;
    private boolean surfaceReady;
    private boolean gfxPending;
    private boolean gfxActive;
    private String gfxSource = "";

    @Override
    protected void onCreate(Bundle savedInstanceState) {
        super.onCreate(savedInstanceState);
        installCrashHandler();
        try {
            buildUi();
        } catch (Throwable t) {
            showFatal(t);
        }
    }

    private void buildUi() {
        prefs = getSharedPreferences(PREFS, MODE_PRIVATE);
        copyAsset("music.wav");
        try {
            getWindow().setStatusBarColor(Color.rgb(18, 20, 26));
            getWindow().setNavigationBarColor(Color.rgb(18, 20, 26));
        } catch (Throwable ignored) {
        }

        LinearLayout root = new LinearLayout(this);
        root.setOrientation(LinearLayout.VERTICAL);
        root.setBackgroundColor(Color.rgb(24, 26, 32));

        root.addView(buildToolbar(), new LinearLayout.LayoutParams(
                ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT));

        editor = new EditText(this);
        editor.setText(prefs.getString(KEY_SOURCE, SAMPLE));
        editor.setTypeface(Typeface.MONOSPACE);
        editor.setTextSize(14f);
        editor.setTextColor(Color.rgb(230, 232, 238));
        editor.setHintTextColor(Color.rgb(130, 135, 150));
        editor.setBackgroundColor(Color.rgb(32, 35, 43));
        editor.setGravity(Gravity.TOP | Gravity.START);
        editor.setPadding(24, 16, 24, 16);
        editor.setVerticalScrollBarEnabled(true);
        editor.setHorizontalScrollBarEnabled(false);
        editor.setInputType(InputType.TYPE_CLASS_TEXT
                | InputType.TYPE_TEXT_FLAG_MULTI_LINE
                | InputType.TYPE_TEXT_FLAG_NO_SUGGESTIONS
                | InputType.TYPE_TEXT_FLAG_AUTO_CORRECT);

        root.addView(editor, new LinearLayout.LayoutParams(
                ViewGroup.LayoutParams.MATCH_PARENT, 0, 3f));

        TextView outputTitle = new TextView(this);
        outputTitle.setText("Вывод");
        outputTitle.setTextColor(Color.rgb(150, 155, 170));
        outputTitle.setTextSize(12f);
        outputTitle.setPadding(24, 8, 24, 4);
        outputTitle.setBackgroundColor(Color.rgb(18, 20, 25));
        root.addView(outputTitle);

        output = new TextView(this);
        output.setTypeface(Typeface.MONOSPACE);
        output.setTextSize(13f);
        output.setTextColor(Color.rgb(180, 230, 190));
        output.setBackgroundColor(Color.rgb(18, 20, 25));
        output.setPadding(24, 8, 24, 16);
        output.setTextIsSelectable(true);

        ScrollView outputScroll = new ScrollView(this);
        outputScroll.setBackgroundColor(Color.rgb(18, 20, 25));
        outputScroll.addView(output, new ViewGroup.LayoutParams(
                ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT));
        root.addView(outputScroll, new LinearLayout.LayoutParams(
                ViewGroup.LayoutParams.MATCH_PARENT, 0, 2f));

        status = new TextView(this);
        status.setText("Готово");
        status.setTextSize(11f);
        status.setTextColor(Color.rgb(150, 155, 170));
        status.setBackgroundColor(Color.rgb(28, 31, 39));
        status.setPadding(24, 6, 24, 6);
        root.addView(status, new LinearLayout.LayoutParams(
                ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT));

        frame = new FrameLayout(this);
        frame.setBackgroundColor(Color.rgb(24, 26, 32));
        frame.addView(root, new FrameLayout.LayoutParams(
                ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.MATCH_PARENT));

        gfxView = new SurfaceView(this);
        gfxView.setVisibility(View.GONE);
        gfxView.setBackgroundColor(Color.BLACK);
        gfxView.getHolder().addCallback(new GfxSurfaceCallback(this));
        gfxView.setOnTouchListener(new GfxTouchListener(this));
        frame.addView(gfxView, new FrameLayout.LayoutParams(
                ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.MATCH_PARENT));

        setContentView(frame);
        updateStatus();
        if (loadError != null) {
            output.setText("Не удалось загрузить нативную библиотеку:\n" + loadError);
        } else {
            showLastCrash();
        }
    }

    private void showFatal(Throwable error) {
        try {
            Log.e(TAG, "onCreate", error);
            StringWriter writer = new StringWriter();
            error.printStackTrace(new PrintWriter(writer));
            TextView view = new TextView(this);
            view.setText("Iskra не смогла запуститься:\n\n" + writer.toString());
            view.setTextSize(13f);
            view.setTextColor(Color.rgb(235, 238, 245));
            view.setBackgroundColor(Color.rgb(24, 26, 32));
            view.setPadding(24, 24, 24, 24);
            view.setTextIsSelectable(true);
            setContentView(view);
        } catch (Throwable ignored) {
        }
    }

    private void installCrashHandler() {
        final Thread.UncaughtExceptionHandler previous =
                Thread.getDefaultUncaughtExceptionHandler();
        Thread.setDefaultUncaughtExceptionHandler(new CrashHandler(this, previous));
    }

    private View buildToolbar() {
        LinearLayout bar = new LinearLayout(this);
        bar.setOrientation(LinearLayout.HORIZONTAL);
        bar.setBackgroundColor(Color.rgb(38, 42, 52));
        bar.setPadding(8, 8, 8, 8);

        runButton = makeButton("▶ Запустить", BTN_RUN);
        bar.addView(runButton);
        bar.addView(makeButton("Открыть", BTN_OPEN));
        bar.addView(makeButton("Сохранить", BTN_SAVE));
        bar.addView(makeButton("Примеры", BTN_EXAMPLES));
        bar.addView(makeButton("Поделиться", BTN_SHARE));
        bar.addView(makeButton("Очистить", BTN_CLEAR));

        HorizontalScrollView scroll = new HorizontalScrollView(this);
        scroll.setHorizontalScrollBarEnabled(false);
        scroll.addView(bar);
        return scroll;
    }

    private Button makeButton(String text, int id) {
        Button b = new Button(this);
        b.setText(text);
        b.setAllCaps(false);
        b.setTextSize(13f);
        b.setTextColor(Color.rgb(235, 238, 245));
        b.setBackgroundColor(Color.rgb(58, 64, 80));
        b.setId(id);
        b.setOnClickListener(this);
        LinearLayout.LayoutParams lp = new LinearLayout.LayoutParams(
                ViewGroup.LayoutParams.WRAP_CONTENT, ViewGroup.LayoutParams.WRAP_CONTENT);
        lp.setMargins(0, 0, 8, 0);
        b.setLayoutParams(lp);
        return b;
    }

    @Override
    public void onClick(View view) {
        try {
            switch (view.getId()) {
                case BTN_RUN:
                    runCode();
                    break;
                case BTN_OPEN:
                    openFile();
                    break;
                case BTN_SAVE:
                    saveToFile();
                    break;
                case BTN_EXAMPLES:
                    showExamples();
                    break;
                case BTN_SHARE:
                    shareCode();
                    break;
                case BTN_CLEAR:
                    output.setText("");
                    break;
                default:
                    break;
            }
        } catch (Throwable t) {
            reportError("Нажатие", t);
        }
    }

    @Override
    public void onClick(DialogInterface dialog, int which) {
        try {
            if (which >= 0 && which < EXAMPLE_SOURCES.length) {
                editor.setText(EXAMPLE_SOURCES[which]);
                saveSource();
                output.setText("");
                updateStatus();
            }
        } catch (Throwable t) {
            reportError("Пример", t);
        }
    }

    private void reportError(String where, Throwable t) {
        try {
            Log.e(TAG, where, t);
            output.setText("Ошибка (" + where + "):\n" + t);
        } catch (Throwable ignored) {
        }
    }

    private void saveSource() {
        prefs.edit().putString(KEY_SOURCE, editor.getText().toString()).apply();
    }

    private void updateStatus() {
        if (status == null || editor == null) return;
        String text = editor.getText().toString();
        int lines = 1;
        for (int i = 0; i < text.length(); i++) if (text.charAt(i) == '\n') lines++;
        status.setText("Строк: " + lines + " · Символов: " + text.length() + " · Iskra 0.1.0");
    }

    private void saveToFile() {
        try {
            File file = new File(getFilesDir(), "main.isk");
            FileOutputStream fos = new FileOutputStream(file);
            fos.write(editor.getText().toString().getBytes("UTF-8"));
            fos.close();
            saveSource();
            Toast.makeText(this, "Сохранено: " + file.getName(), Toast.LENGTH_SHORT).show();
        } catch (Throwable t) {
            reportError("Сохранение", t);
        }
    }

    private void shareCode() {
        try {
            Intent send = new Intent(Intent.ACTION_SEND);
            send.setType("text/plain");
            send.putExtra(Intent.EXTRA_SUBJECT, "Iskra");
            send.putExtra(Intent.EXTRA_TEXT, editor.getText().toString());
            startActivity(Intent.createChooser(send, "Поделиться кодом Iskra"));
        } catch (Throwable t) {
            reportError("Поделиться", t);
        }
    }

    private void showExamples() {
        try {
            new AlertDialog.Builder(this)
                .setTitle("Примеры Iskra")
                .setItems(EXAMPLE_NAMES, this)
                .setNegativeButton("Отмена", null)
                .show();
        } catch (Throwable t) {
            reportError("Примеры", t);
        }
    }

    private void copyAsset(String name) {
        File out = new File(getCacheDir(), name);
        if (out.exists() && out.length() > 0) return;
        try (InputStream in = getAssets().open(name);
             FileOutputStream fos = new FileOutputStream(out)) {
            byte[] buffer = new byte[8192];
            int n;
            while ((n = in.read(buffer)) > 0) fos.write(buffer, 0, n);
        } catch (Throwable ignored) {
        }
    }

    private void runCode() {
        if (loadError != null) {
            output.setText("Нативная библиотека не загрузилась:\n" + loadError);
            return;
        }
        if (gfxActive || gfxPending) return;
        saveSource();
        updateStatus();
        String source = editor.getText().toString();
        if (source.contains("gfx.")) {
            startGraphics(source);
        } else {
            startRun(source, false);
        }
    }

    private void startGraphics(String source) {
        gfxSource = source;
        gfxActive = true;
        output.setText("");
        status.setText("Графика · кнопка «Назад» останавливает");
        gfxView.setVisibility(View.VISIBLE);
        runButton.setEnabled(false);
        if (surfaceReady && gfxSurface != null && gfxSurface.isValid()) {
            nativeSurface(gfxSurface, gfxSurfaceWidth, gfxSurfaceHeight);
            startRun(source, true);
        } else {
            gfxPending = true;
            frame.postDelayed(new GfxStartTimeout(this), 4000);
        }
    }

    private void startRun(String source, boolean graphics) {
        runButton.setEnabled(false);
        if (!graphics) {
            output.setText("Запуск...");
            status.setText("Выполняется...");
        }
        /* A large explicit stack keeps the interpreter safe even on devices
         * with a small default pthread stack (the VM itself lives on the heap). */
        new Thread(null, new RunTask(this, source), "iskra-run", 8 * 1024 * 1024).start();
    }

    private static final class GfxStartTimeout implements Runnable {
        private final MainActivity activity;

        GfxStartTimeout(MainActivity activity) {
            this.activity = activity;
        }

        @Override
        public void run() {
            if (!activity.gfxPending) return;
            activity.gfxPending = false;
            activity.gfxActive = false;
            activity.surfaceReady = false;
            activity.gfxView.setVisibility(View.GONE);
            activity.runButton.setEnabled(true);
            activity.output.setText("Не удалось создать графическую поверхность.\n"
                    + "Попробуйте запустить ещё раз.");
            activity.status.setText("Готово");
        }
    }

    private static final class GfxTouchListener implements View.OnTouchListener {
        private final MainActivity activity;

        GfxTouchListener(MainActivity activity) {
            this.activity = activity;
        }

        @Override
        public boolean onTouch(View view, MotionEvent event) {
            try {
                int action = event.getActionMasked();
                int down = (action == MotionEvent.ACTION_DOWN
                        || action == MotionEvent.ACTION_MOVE) ? 1 : 0;
                activity.nativeTouch((int)event.getX(), (int)event.getY(), down);
            } catch (Throwable ignored) {
            }
            return true;
        }
    }

    private static final class GfxSurfaceCallback implements SurfaceHolder.Callback {
        private final MainActivity activity;

        GfxSurfaceCallback(MainActivity activity) {
            this.activity = activity;
        }

        @Override
        public void surfaceCreated(SurfaceHolder holder) {
            try {
                activity.surfaceReady = true;
                int width = holder.getSurfaceFrame().width();
                int height = holder.getSurfaceFrame().height();
                if (width <= 0) width = activity.gfxView.getWidth();
                if (height <= 0) height = activity.gfxView.getHeight();
                activity.gfxSurface = holder.getSurface();
                activity.gfxSurfaceWidth = width;
                activity.gfxSurfaceHeight = height;
                activity.nativeSurface(holder.getSurface(), width, height);
                if (activity.gfxPending) {
                    activity.gfxPending = false;
                    activity.startRun(activity.gfxSource, true);
                }
            } catch (Throwable t) {
                activity.reportError("Графика", t);
            }
        }

        @Override
        public void surfaceChanged(SurfaceHolder holder, int format, int width, int height) {
            try {
                activity.gfxSurfaceWidth = width;
                activity.gfxSurfaceHeight = height;
                activity.nativeResize(width, height);
            } catch (Throwable ignored) {
            }
        }

        @Override
        public void surfaceDestroyed(SurfaceHolder holder) {
            try {
                activity.surfaceReady = false;
                activity.gfxPending = false;
                activity.gfxSurface = null;
                activity.nativeSurfaceDestroyed();
            } catch (Throwable ignored) {
            }
        }
    }

    @Override
    public void onBackPressed() {
        if (gfxActive) {
            status.setText("Останавливаю графику...");
            nativeStop();
            return;
        }
        super.onBackPressed();
    }

    private void openFile() {
        Intent intent = new Intent(Intent.ACTION_OPEN_DOCUMENT);
        intent.addCategory(Intent.CATEGORY_OPENABLE);
        intent.setType("*/*");
        try {
            startActivityForResult(intent, PICK_FILE);
        } catch (Throwable t) {
            reportError("Открытие файла", t);
        }
    }

    @Override
    protected void onActivityResult(int requestCode, int resultCode, Intent data) {
        super.onActivityResult(requestCode, resultCode, data);
        if (requestCode != PICK_FILE || resultCode != RESULT_OK || data == null) return;
        Uri uri = data.getData();
        if (uri == null) return;
        try {
            InputStream in = getContentResolver().openInputStream(uri);
            if (in == null) throw new Exception("cannot open");
            BufferedReader reader = new BufferedReader(new InputStreamReader(in, "UTF-8"));
            StringBuilder sb = new StringBuilder();
            String line;
            while ((line = reader.readLine()) != null) {
                sb.append(line).append('\n');
            }
            reader.close();
            editor.setText(sb.toString());
            saveSource();
            updateStatus();
            output.setText("");
        } catch (Throwable t) {
            reportError("Чтение файла", t);
        }
    }

    @Override
    protected void onPause() {
        super.onPause();
        try {
            if (gfxActive) nativeStop();
            saveSource();
            updateStatus();
            Audio.stop();
        } catch (Throwable t) {
            Log.e(TAG, "onPause", t);
        }
    }

    private void showLastCrash() {
        File file = new File(getFilesDir(), CRASH_FILE);
        if (!file.exists() || file.length() == 0) return;
        try {
            int size = (int)Math.min(file.length(), 20000L);
            byte[] data = new byte[size];
            FileInputStream in = new FileInputStream(file);
            int got = in.read(data);
            in.close();
            String text = got > 0 ? new String(data, 0, got, "UTF-8") : "";
            output.setText("Прошлый запуск завершился ошибкой:\n\n" + text);
        } catch (Throwable t) {
            Log.e(TAG, "showLastCrash", t);
        } finally {
            file.delete();
        }
    }

    private static final class RunTask implements Runnable {
        private final MainActivity activity;
        private final String source;

        RunTask(MainActivity activity, String source) {
            this.activity = activity;
            this.source = source;
        }

        @Override
        public void run() {
            String result;
            try {
                result = activity.nativeRun(source, "main.isk",
                        activity.getCacheDir().getAbsolutePath());
            } catch (Throwable t) {
                result = "Ошибка: " + t;
            }
            activity.runOnUiThread(new UiTask(activity,
                    result == null ? "" : result));
        }
    }

    private static final class UiTask implements Runnable {
        private final MainActivity activity;
        private final String text;

        UiTask(MainActivity activity, String text) {
            this.activity = activity;
            this.text = text;
        }

        @Override
        public void run() {
            if (activity.isFinishing()) return;
            if (activity.gfxActive) {
                activity.gfxActive = false;
                activity.gfxPending = false;
                activity.gfxView.setVisibility(View.GONE);
            }
            activity.output.setText(text);
            activity.runButton.setEnabled(true);
            activity.updateStatus();
        }
    }

    private static final class CrashHandler implements Thread.UncaughtExceptionHandler {
        private final MainActivity activity;
        private final Thread.UncaughtExceptionHandler previous;

        CrashHandler(MainActivity activity, Thread.UncaughtExceptionHandler previous) {
            this.activity = activity;
            this.previous = previous;
        }

        @Override
        public void uncaughtException(Thread thread, Throwable error) {
            try {
                StringWriter writer = new StringWriter();
                error.printStackTrace(new PrintWriter(writer));
                FileOutputStream fos = new FileOutputStream(
                        new File(activity.getFilesDir(), CRASH_FILE));
                fos.write(writer.toString().getBytes("UTF-8"));
                fos.close();
                Log.e(TAG, "uncaught", error);
            } catch (Throwable ignored) {
            }
            if (previous != null) previous.uncaughtException(thread, error);
        }
    }
}
