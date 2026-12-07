package com.iskra.app;

import android.app.Application;
import android.util.Log;

import java.io.FileOutputStream;
import java.io.PrintWriter;
import java.io.StringWriter;

/** Installs a crash logger before any activity is created. */
public class IskraApp extends Application {
    private static final String TAG = "Iskra";
    static final String CRASH_FILE = "crash.txt";

    @Override
    public void onCreate() {
        super.onCreate();
        Thread.UncaughtExceptionHandler previous =
                Thread.getDefaultUncaughtExceptionHandler();
        Thread.setDefaultUncaughtExceptionHandler(new Handler(this, previous));
    }

    void writeCrash(Throwable error) {
        try {
            StringWriter writer = new StringWriter();
            error.printStackTrace(new PrintWriter(writer));
            FileOutputStream out = openFileOutput(CRASH_FILE, MODE_PRIVATE);
            out.write(writer.toString().getBytes("UTF-8"));
            out.close();
        } catch (Throwable ignored) {
        }
    }

    private static final class Handler implements Thread.UncaughtExceptionHandler {
        private final IskraApp app;
        private final Thread.UncaughtExceptionHandler previous;

        Handler(IskraApp app, Thread.UncaughtExceptionHandler previous) {
            this.app = app;
            this.previous = previous;
        }

        @Override
        public void uncaughtException(Thread thread, Throwable error) {
            Log.e(TAG, "uncaught on " + thread.getName(), error);
            app.writeCrash(error);
            if (previous != null) previous.uncaughtException(thread, error);
        }
    }
}
