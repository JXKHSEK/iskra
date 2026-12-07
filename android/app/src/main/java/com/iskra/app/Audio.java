package com.iskra.app;

import android.media.MediaPlayer;

/** MediaPlayer wrapper used by Iskra's `music` builtins. */
public final class Audio {
    private static MediaPlayer player;

    private Audio() {}

    public static synchronized void play(String path, boolean loop) throws Exception {
        stop();
        MediaPlayer created = new MediaPlayer();
        try {
            created.setDataSource(path);
            created.setLooping(loop);
            created.prepare();
            created.start();
            player = created;
        } catch (Exception e) {
            try { created.release(); } catch (Exception ignored) {}
            throw e;
        }
    }

    public static synchronized void stop() {
        if (player == null) return;
        try {
            if (player.isPlaying()) player.stop();
        } catch (Exception ignored) {
        }
        try {
            player.release();
        } catch (Exception ignored) {
        }
        player = null;
    }

    public static synchronized void pause() {
        try {
            if (player != null && player.isPlaying()) player.pause();
        } catch (Exception ignored) {
        }
    }

    public static synchronized void resume() {
        try {
            if (player != null && !player.isPlaying()) player.start();
        } catch (Exception ignored) {
        }
    }

    public static synchronized boolean isPlaying() {
        try {
            return player != null && player.isPlaying();
        } catch (Exception e) {
            return false;
        }
    }

    public static synchronized void setVolume(float value) {
        try {
            if (player != null) player.setVolume(value, value);
        } catch (Exception ignored) {
        }
    }

    public static synchronized float position() {
        try {
            return player == null ? 0f : player.getCurrentPosition() / 1000f;
        } catch (Exception e) {
            return 0f;
        }
    }

    public static synchronized float length() {
        try {
            return player == null ? 0f : player.getDuration() / 1000f;
        } catch (Exception e) {
            return 0f;
        }
    }
}
