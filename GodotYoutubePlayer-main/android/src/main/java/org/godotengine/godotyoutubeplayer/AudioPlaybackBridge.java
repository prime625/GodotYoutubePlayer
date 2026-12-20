package org.godotengine.godotyoutubeplayer;

import android.app.Activity;
import android.content.Context;
import android.content.pm.PackageManager;
import android.content.Intent;
import android.os.Build;
import android.util.Log;

/** Static entry point used by the Godot GDExtension through JavaClassWrapper. */
public final class AudioPlaybackBridge {
    private static final String TAG = "GodotNativeAudio";
    private static volatile boolean serviceRequested = false;

    private AudioPlaybackBridge() {}

    private static boolean send(Context context, Intent intent) {
        if (context == null) {
            Log.e(TAG, "Cannot control audio playback: Android Context is null.");
            return false;
        }
        try {
            intent.setClass(context, AudioPlaybackService.class);
            // Only PLAY promotes a new service to the foreground. Control actions
            // use startService because the active playback service is already foreground.
            boolean isPlay = AudioPlaybackService.ACTION_PLAY.equals(intent.getAction());
            if (!isPlay && !serviceRequested) return false;
            if (Build.VERSION.SDK_INT >= 26 && isPlay) {
                context.startForegroundService(intent);
            } else {
                context.startService(intent);
            }
            if (isPlay) serviceRequested = true;
            if (AudioPlaybackService.ACTION_STOP.equals(intent.getAction())) serviceRequested = false;
            return true;
        } catch (Throwable error) {
            Log.e(TAG, "Could not communicate with AudioPlaybackService", error);
            return false;
        }
    }

    public static boolean play(Context context, String uri, String title, String artist, String artworkUri) {
        Intent intent = new Intent();
        intent.setAction(AudioPlaybackService.ACTION_PLAY);
        intent.putExtra(AudioPlaybackService.EXTRA_URI, uri == null ? "" : uri);
        intent.putExtra(AudioPlaybackService.EXTRA_TITLE, title == null ? "" : title);
        intent.putExtra(AudioPlaybackService.EXTRA_ARTIST, artist == null ? "" : artist);
        intent.putExtra(AudioPlaybackService.EXTRA_ARTWORK_URI, artworkUri == null ? "" : artworkUri);
        return send(context, intent);
    }

    public static boolean pause(Context context) {
        Intent intent = new Intent();
        intent.setAction(AudioPlaybackService.ACTION_PAUSE);
        return send(context, intent);
    }

    public static boolean resume(Context context) {
        Intent intent = new Intent();
        intent.setAction(AudioPlaybackService.ACTION_RESUME);
        return send(context, intent);
    }

    public static boolean stop(Context context) {
        Intent intent = new Intent();
        intent.setAction(AudioPlaybackService.ACTION_STOP);
        return send(context, intent);
    }

    public static boolean seek(Context context, double seconds) {
        Intent intent = new Intent();
        intent.setAction(AudioPlaybackService.ACTION_SEEK);
        intent.putExtra(AudioPlaybackService.EXTRA_POSITION_MS, (long) Math.max(0.0, seconds * 1000.0));
        return send(context, intent);
    }

    public static boolean setVolume(Context context, double volume) {
        Intent intent = new Intent();
        intent.setAction(AudioPlaybackService.ACTION_SET_VOLUME);
        intent.putExtra(AudioPlaybackService.EXTRA_VOLUME, (float) Math.max(0.0, Math.min(1.0, volume)));
        return send(context, intent);
    }

    public static boolean requestNotificationPermission(Context context) {
        if (Build.VERSION.SDK_INT < 33) return true;
        if (!(context instanceof Activity)) return false;
        Activity activity = (Activity) context;
        if (activity.checkSelfPermission("android.permission.POST_NOTIFICATIONS") == PackageManager.PERMISSION_GRANTED) {
            return true;
        }
        try {
            activity.runOnUiThread(() -> {
                if (Build.VERSION.SDK_INT >= 33
                        && activity.checkSelfPermission("android.permission.POST_NOTIFICATIONS") != PackageManager.PERMISSION_GRANTED) {
                    activity.requestPermissions(new String[] { "android.permission.POST_NOTIFICATIONS" }, 42874);
                }
            });
            return true;
        } catch (Throwable error) {
            Log.w(TAG, "Could not request notification permission", error);
            return false;
        }
    }

    public static void onServiceStopped() {
        serviceRequested = false;
    }

    public static String getSnapshot(Context context) {
        return AudioPlaybackService.getSnapshot();
    }
}
