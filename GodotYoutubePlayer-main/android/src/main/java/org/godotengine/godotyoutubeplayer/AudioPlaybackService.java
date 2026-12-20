package org.godotengine.godotyoutubeplayer;

import android.app.Notification;
import android.app.NotificationChannel;
import android.app.NotificationManager;
import android.app.PendingIntent;
import android.app.Service;
import android.content.Context;
import android.content.Intent;
import android.content.pm.ServiceInfo;
import android.media.AudioAttributes;
import android.media.AudioFocusRequest;
import android.media.AudioManager;
import android.media.MediaPlayer;
import android.media.MediaMetadata;
import android.media.session.MediaSession;
import android.media.session.PlaybackState;
import android.net.Uri;
import android.os.Build;
import android.os.Handler;
import android.os.IBinder;
import android.os.Looper;
import android.os.PowerManager;
import android.util.Log;

import java.io.IOException;

/**
 * Foreground Android audio service for direct media URIs the host app is
 * authorized to play. It intentionally does not resolve, download, or extract
 * audio from YouTube URLs/pages.
 */
public final class AudioPlaybackService extends Service {
    private static final String TAG = "GodotNativeAudio";
    private static final String CHANNEL_ID = "godot_native_audio";
    private static final int NOTIFICATION_ID = 42871;

    public static final String ACTION_PLAY = "org.godotengine.godotyoutubeplayer.action.PLAY";
    public static final String ACTION_PAUSE = "org.godotengine.godotyoutubeplayer.action.PAUSE";
    public static final String ACTION_RESUME = "org.godotengine.godotyoutubeplayer.action.RESUME";
    public static final String ACTION_STOP = "org.godotengine.godotyoutubeplayer.action.STOP";
    public static final String ACTION_SEEK = "org.godotengine.godotyoutubeplayer.action.SEEK";
    public static final String ACTION_SET_VOLUME = "org.godotengine.godotyoutubeplayer.action.SET_VOLUME";

    public static final String EXTRA_URI = "audio_uri";
    public static final String EXTRA_TITLE = "audio_title";
    public static final String EXTRA_ARTIST = "audio_artist";
    public static final String EXTRA_ARTWORK_URI = "audio_artwork_uri";
    public static final String EXTRA_POSITION_MS = "audio_position_ms";
    public static final String EXTRA_VOLUME = "audio_volume";

    // Values shared with the GDExtension. The string is a compact state snapshot:
    // state|position_seconds|duration_seconds|URI-encoded-error-or-dash
    private static volatile String publishedSnapshot = "0|0|0|-";

    private final Handler handler = new Handler(Looper.getMainLooper());
    private MediaPlayer mediaPlayer;
    private MediaSession mediaSession;
    private AudioManager audioManager;
    private AudioFocusRequest audioFocusRequest;
    private AudioManager.OnAudioFocusChangeListener audioFocusListener;
    private String currentUri = "";
    private String currentTitle = "Audio";
    private String currentArtist = "";
    private String currentArtworkUri = "";
    private String lastError = "";
    private int state = 0; // 0 idle, 1 preparing, 2 playing, 3 paused, 4 completed, 5 error
    private float volume = 1.0f;
    private boolean hasAudioFocus = false;

    private final Runnable snapshotTicker = new Runnable() {
        @Override public void run() {
            publishSnapshot();
            if (state == 1 || state == 2 || state == 3) handler.postDelayed(this, 400);
        }
    };

    public static String getSnapshot() {
        return publishedSnapshot;
    }

    @Override
    public void onCreate() {
        super.onCreate();
        audioManager = (AudioManager) getSystemService(AUDIO_SERVICE);
        createNotificationChannel();
        createMediaSession();
        publishSnapshot();
    }

    @Override
    public int onStartCommand(Intent intent, int flags, int startId) {
        if (intent == null || intent.getAction() == null) return START_NOT_STICKY;
        String action = intent.getAction();

        if (ACTION_PLAY.equals(action)) {
            String uri = intent.getStringExtra(EXTRA_URI);
            String title = intent.getStringExtra(EXTRA_TITLE);
            String artist = intent.getStringExtra(EXTRA_ARTIST);
            String artwork = intent.getStringExtra(EXTRA_ARTWORK_URI);
            startForegroundCompat(buildNotification());
            prepareTrack(uri, title, artist, artwork);
        } else if (ACTION_PAUSE.equals(action)) {
            pausePlayback();
        } else if (ACTION_RESUME.equals(action)) {
            resumePlayback();
        } else if (ACTION_STOP.equals(action)) {
            stopPlayback(true);
        } else if (ACTION_SEEK.equals(action)) {
            seekTo(intent.getLongExtra(EXTRA_POSITION_MS, 0L));
        } else if (ACTION_SET_VOLUME.equals(action)) {
            setPlayerVolume(intent.getFloatExtra(EXTRA_VOLUME, 1.0f));
        }
        return START_NOT_STICKY;
    }

    private void createMediaSession() {
        mediaSession = new MediaSession(this, "GodotNativeAudioPlayer");
        mediaSession.setFlags(MediaSession.FLAG_HANDLES_MEDIA_BUTTONS | MediaSession.FLAG_HANDLES_TRANSPORT_CONTROLS);
        mediaSession.setCallback(new MediaSession.Callback() {
            @Override public void onPlay() { resumePlayback(); }
            @Override public void onPause() { pausePlayback(); }
            @Override public void onStop() { stopPlayback(true); }
            @Override public void onSeekTo(long position) { seekTo(position); }
        }, handler);
        mediaSession.setActive(true);
    }

    private void prepareTrack(String uriText, String title, String artist, String artworkUri) {
        if (uriText == null || uriText.trim().isEmpty()) {
            fail("Audio URI is empty.");
            return;
        }
        String lower = uriText.toLowerCase();
        if (lower.contains("youtube.com/") || lower.contains("youtu.be/") || lower.contains("youtube-nocookie.com/") || lower.contains("googlevideo.com/")) {
            fail("Use a direct audio media URI or an authorized local media URI, not a YouTube page URL.");
            return;
        }

        releasePlayer();
        currentUri = uriText.trim();
        currentTitle = title == null || title.trim().isEmpty() ? "Audio" : title.trim();
        currentArtist = artist == null ? "" : artist.trim();
        currentArtworkUri = artworkUri == null ? "" : artworkUri.trim();
        lastError = "";
        state = 1;
        updateMediaMetadata();
        updateMediaSessionState(PlaybackState.STATE_CONNECTING, 0L, 0.0f);
        publishSnapshot();
        handler.removeCallbacks(snapshotTicker);
        handler.post(snapshotTicker);
        updateNotification();

        if (!requestAudioFocus()) {
            fail("Android audio focus was denied by another app.");
            return;
        }

        try {
            mediaPlayer = new MediaPlayer();
            mediaPlayer.setAudioAttributes(new AudioAttributes.Builder()
                    .setUsage(AudioAttributes.USAGE_MEDIA)
                    .setContentType(AudioAttributes.CONTENT_TYPE_MUSIC)
                    .build());
            mediaPlayer.setWakeMode(getApplicationContext(), PowerManager.PARTIAL_WAKE_LOCK);
            mediaPlayer.setVolume(volume, volume);
            mediaPlayer.setOnPreparedListener(player -> {
                try {
                    player.start();
                    state = 2;
                    updateMediaMetadata();
                    updateMediaSessionState(PlaybackState.STATE_PLAYING, player.getCurrentPosition(), 1.0f);
                    updateNotification();
                    publishSnapshot();
                } catch (Throwable error) {
                    fail("Could not start audio playback: " + error.getMessage());
                }
            });
            mediaPlayer.setOnCompletionListener(player -> {
                state = 4;
                updateMediaSessionState(PlaybackState.STATE_STOPPED, getSafeDuration(), 0.0f);
                updateNotification();
                publishSnapshot();
                abandonAudioFocus();
            });
            mediaPlayer.setOnErrorListener((player, what, extra) -> {
                fail("Android MediaPlayer error (" + what + ", " + extra + "). Check the URI, codec, network access, and server response.");
                return true;
            });

            Uri uri = Uri.parse(currentUri);
            if (uri.getScheme() == null || uri.getScheme().isEmpty()) {
                mediaPlayer.setDataSource(currentUri);
            } else {
                mediaPlayer.setDataSource(this, uri);
            }
            mediaPlayer.prepareAsync();
        } catch (IOException | IllegalArgumentException | SecurityException error) {
            fail("Could not open audio source: " + error.getMessage());
        } catch (Throwable error) {
            fail("Audio preparation failed: " + error.getMessage());
        }
    }

    private boolean requestAudioFocus() {
        if (audioManager == null) return true;
        if (audioFocusListener == null) {
            audioFocusListener = change -> {
                if (change == AudioManager.AUDIOFOCUS_LOSS) {
                    pausePlayback();
                    abandonAudioFocus();
                } else if (change == AudioManager.AUDIOFOCUS_LOSS_TRANSIENT) {
                    pausePlayback();
                } else if (change == AudioManager.AUDIOFOCUS_LOSS_TRANSIENT_CAN_DUCK) {
                    if (mediaPlayer != null) {
                        try { mediaPlayer.setVolume(volume * 0.2f, volume * 0.2f); }
                        catch (Throwable ignored) {}
                    }
                } else if (change == AudioManager.AUDIOFOCUS_GAIN) {
                    setPlayerVolume(volume);
                }
            };
        }
        if (Build.VERSION.SDK_INT >= 26) {
            if (audioFocusRequest == null) {
                audioFocusRequest = new AudioFocusRequest.Builder(AudioManager.AUDIOFOCUS_GAIN)
                        .setAudioAttributes(new AudioAttributes.Builder()
                                .setUsage(AudioAttributes.USAGE_MEDIA)
                                .setContentType(AudioAttributes.CONTENT_TYPE_MUSIC)
                                .build())
                        .setOnAudioFocusChangeListener(audioFocusListener, handler)
                        .setAcceptsDelayedFocusGain(false)
                        .build();
            }
            hasAudioFocus = audioManager.requestAudioFocus(audioFocusRequest) == AudioManager.AUDIOFOCUS_REQUEST_GRANTED;
        } else {
            //noinspection deprecation
            hasAudioFocus = audioManager.requestAudioFocus(audioFocusListener,
                    AudioManager.STREAM_MUSIC, AudioManager.AUDIOFOCUS_GAIN) == AudioManager.AUDIOFOCUS_REQUEST_GRANTED;
        }
        return hasAudioFocus;
    }

    private void abandonAudioFocus() {
        if (!hasAudioFocus || audioManager == null) return;
        if (Build.VERSION.SDK_INT >= 26 && audioFocusRequest != null) {
            audioManager.abandonAudioFocusRequest(audioFocusRequest);
        } else if (audioFocusListener != null) {
            //noinspection deprecation
            audioManager.abandonAudioFocus(audioFocusListener);
        }
        hasAudioFocus = false;
    }

    private void pausePlayback() {
        try {
            if (mediaPlayer != null && state == 2 && mediaPlayer.isPlaying()) {
                mediaPlayer.pause();
                state = 3;
                updateMediaSessionState(PlaybackState.STATE_PAUSED, mediaPlayer.getCurrentPosition(), 0.0f);
                updateNotification();
                publishSnapshot();
            }
        } catch (Throwable error) {
            fail("Could not pause audio: " + error.getMessage());
        }
    }

    private void resumePlayback() {
        if (state == 4 && !currentUri.isEmpty()) {
            prepareTrack(currentUri, currentTitle, currentArtist, currentArtworkUri);
            return;
        }
        if (state == 3 && mediaPlayer != null) {
            if (!requestAudioFocus()) {
                fail("Android audio focus was denied by another app.");
                return;
            }
            try {
                mediaPlayer.start();
                state = 2;
                updateMediaSessionState(PlaybackState.STATE_PLAYING, mediaPlayer.getCurrentPosition(), 1.0f);
                updateNotification();
                publishSnapshot();
            } catch (Throwable error) {
                fail("Could not resume audio: " + error.getMessage());
            }
        }
    }

    private void seekTo(long positionMs) {
        if (mediaPlayer == null || (state != 2 && state != 3)) return;
        int safePosition = (int) Math.max(0L, Math.min(positionMs, getSafeDuration()));
        try {
            if (Build.VERSION.SDK_INT >= 26) mediaPlayer.seekTo(safePosition, MediaPlayer.SEEK_CLOSEST_SYNC);
            else mediaPlayer.seekTo(safePosition);
            publishSnapshot();
        } catch (Throwable error) {
            fail("Could not seek audio: " + error.getMessage());
        }
    }

    private void setPlayerVolume(float requestedVolume) {
        volume = Math.max(0.0f, Math.min(1.0f, requestedVolume));
        if (mediaPlayer != null) {
            try { mediaPlayer.setVolume(volume, volume); }
            catch (Throwable error) { Log.w(TAG, "Volume change failed", error); }
        }
    }

    private void stopPlayback(boolean stopService) {
        releasePlayer();
        state = 0;
        lastError = "";
        updateMediaSessionState(PlaybackState.STATE_STOPPED, 0L, 0.0f);
        if (mediaSession != null) mediaSession.setActive(false);
        abandonAudioFocus();
        handler.removeCallbacks(snapshotTicker);
        publishSnapshot();
        stopForeground(true);
        if (stopService) stopSelf();
    }

    private void fail(String message) {
        lastError = message == null ? "Unknown audio playback error." : message;
        state = 5;
        releasePlayer();
        updateMediaSessionState(PlaybackState.STATE_ERROR, 0L, 0.0f);
        updateNotification();
        publishSnapshot();
        abandonAudioFocus();
        Log.e(TAG, lastError);
    }

    private void releasePlayer() {
        if (mediaPlayer != null) {
            try { mediaPlayer.setOnPreparedListener(null); } catch (Throwable ignored) {}
            try { mediaPlayer.setOnCompletionListener(null); } catch (Throwable ignored) {}
            try { mediaPlayer.setOnErrorListener(null); } catch (Throwable ignored) {}
            try { mediaPlayer.reset(); } catch (Throwable ignored) {}
            try { mediaPlayer.release(); } catch (Throwable ignored) {}
            mediaPlayer = null;
        }
    }

    private int getSafeDuration() {
        try { return mediaPlayer == null ? 0 : Math.max(0, mediaPlayer.getDuration()); }
        catch (Throwable ignored) { return 0; }
    }

    private int getSafePosition() {
        try { return mediaPlayer == null ? 0 : Math.max(0, mediaPlayer.getCurrentPosition()); }
        catch (Throwable ignored) { return 0; }
    }

    private void publishSnapshot() {
        int position = getSafePosition();
        int duration = getSafeDuration();
        String encodedError = lastError.isEmpty() ? "-" : Uri.encode(lastError);
        publishedSnapshot = state + "|" + (position / 1000.0) + "|" + (duration / 1000.0) + "|" + encodedError;
        if (mediaSession != null && (state == 2 || state == 3)) {
            updateMediaSessionState(state == 2 ? PlaybackState.STATE_PLAYING : PlaybackState.STATE_PAUSED,
                    position, state == 2 ? 1.0f : 0.0f);
        }
    }

    private void updateMediaMetadata() {
        if (mediaSession == null) return;
        MediaMetadata.Builder metadata = new MediaMetadata.Builder()
                .putLong(MediaMetadata.METADATA_KEY_DURATION, getSafeDuration())
                .putString(MediaMetadata.METADATA_KEY_TITLE, currentTitle)
                .putString(MediaMetadata.METADATA_KEY_ARTIST, currentArtist)
                .putString(MediaMetadata.METADATA_KEY_DISPLAY_TITLE, currentTitle)
                .putString(MediaMetadata.METADATA_KEY_DISPLAY_SUBTITLE, currentArtist);
        if (!currentArtworkUri.isEmpty()) {
            metadata.putString(MediaMetadata.METADATA_KEY_ART_URI, currentArtworkUri);
            metadata.putString(MediaMetadata.METADATA_KEY_ALBUM_ART_URI, currentArtworkUri);
        }
        mediaSession.setMetadata(metadata.build());
    }

    private void updateMediaSessionState(int playbackState, long positionMs, float speed) {
        if (mediaSession == null) return;
        long actions = PlaybackState.ACTION_PLAY | PlaybackState.ACTION_PAUSE | PlaybackState.ACTION_PLAY_PAUSE
                | PlaybackState.ACTION_STOP | PlaybackState.ACTION_SEEK_TO;
        PlaybackState stateObject = new PlaybackState.Builder()
                .setActions(actions)
                .setState(playbackState, Math.max(0L, positionMs), speed)
                .build();
        mediaSession.setPlaybackState(stateObject);
        if (!mediaSession.isActive()) mediaSession.setActive(true);
    }

    private void createNotificationChannel() {
        if (Build.VERSION.SDK_INT >= 26) {
            NotificationChannel channel = new NotificationChannel(CHANNEL_ID, "Audio playback", NotificationManager.IMPORTANCE_LOW);
            channel.setDescription("Controls for audio played by the app");
            channel.setShowBadge(false);
            NotificationManager manager = (NotificationManager) getSystemService(NOTIFICATION_SERVICE);
            if (manager != null) manager.createNotificationChannel(channel);
        }
    }

    private PendingIntent makeActionPendingIntent(String action, int requestCode) {
        Intent intent = new Intent(this, AudioPlaybackService.class);
        intent.setAction(action);
        int flags = PendingIntent.FLAG_UPDATE_CURRENT;
        if (Build.VERSION.SDK_INT >= 23) flags |= PendingIntent.FLAG_IMMUTABLE;
        return PendingIntent.getService(this, requestCode, intent, flags);
    }

    private Notification buildNotification() {
        int icon = getApplicationInfo().icon;
        if (icon == 0) icon = android.R.drawable.ic_media_play;
        Intent launchIntent = getPackageManager().getLaunchIntentForPackage(getPackageName());
        PendingIntent contentIntent = null;
        if (launchIntent != null) {
            int flags = PendingIntent.FLAG_UPDATE_CURRENT;
            if (Build.VERSION.SDK_INT >= 23) flags |= PendingIntent.FLAG_IMMUTABLE;
            contentIntent = PendingIntent.getActivity(this, 42870, launchIntent, flags);
        }

        boolean playing = state == 1 || state == 2;
        String action = playing ? ACTION_PAUSE : ACTION_RESUME;
        int actionIcon = playing ? android.R.drawable.ic_media_pause : android.R.drawable.ic_media_play;
        String actionTitle = playing ? "Pause" : "Play";

        Notification.Builder builder = Build.VERSION.SDK_INT >= 26
                ? new Notification.Builder(this, CHANNEL_ID)
                : new Notification.Builder(this);
        builder.setSmallIcon(icon)
                .setContentTitle(currentTitle == null || currentTitle.isEmpty() ? "Audio playback" : currentTitle)
                .setContentText(currentArtist)
                .setCategory(Notification.CATEGORY_TRANSPORT)
                .setVisibility(Notification.VISIBILITY_PUBLIC)
                .setOngoing(playing)
                .setOnlyAlertOnce(true)
                .addAction(new Notification.Action.Builder(actionIcon, actionTitle, makeActionPendingIntent(action, 42872)).build())
                .addAction(new Notification.Action.Builder(android.R.drawable.ic_media_stop, "Stop", makeActionPendingIntent(ACTION_STOP, 42873)).build());
        if (contentIntent != null) builder.setContentIntent(contentIntent);
        if (mediaSession != null && Build.VERSION.SDK_INT >= 21) {
            builder.setStyle(new Notification.MediaStyle()
                    .setMediaSession(mediaSession.getSessionToken())
                    .setShowActionsInCompactView(0, 1));
        }
        return builder.build();
    }

    private void startForegroundCompat(Notification notification) {
        if (Build.VERSION.SDK_INT >= 29) {
            startForeground(NOTIFICATION_ID, notification, ServiceInfo.FOREGROUND_SERVICE_TYPE_MEDIA_PLAYBACK);
        } else {
            startForeground(NOTIFICATION_ID, notification);
        }
    }

    private void updateNotification() {
        NotificationManager manager = (NotificationManager) getSystemService(NOTIFICATION_SERVICE);
        if (manager != null) manager.notify(NOTIFICATION_ID, buildNotification());
    }

    @Override
    public void onTaskRemoved(Intent rootIntent) {
        // Keep an explicitly started foreground audio session alive after the
        // Godot task is swiped away. Android still owns the foreground service.
        super.onTaskRemoved(rootIntent);
    }

    @Override
    public void onDestroy() {
        handler.removeCallbacks(snapshotTicker);
        releasePlayer();
        abandonAudioFocus();
        if (mediaSession != null) {
            mediaSession.setActive(false);
            mediaSession.release();
            mediaSession = null;
        }
        stopForeground(true);
        AudioPlaybackBridge.onServiceStopped();
        publishedSnapshot = "0|0|0|-";
        super.onDestroy();
    }

    @Override
    public IBinder onBind(Intent intent) {
        return null;
    }
}
