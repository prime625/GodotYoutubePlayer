# Native Android Audio Player setup

The native audio backend is a separate player from the YouTube embedded player. It accepts direct audio media URIs (`https://.../track.mp3`, `content://...`, `file://...`, or a readable local file path) that the host app is authorized to play. It does not extract, proxy, or download audio from YouTube pages, embedded videos, or googlevideo stream URLs.

## Android project integration

1. Copy **all** Java files in `android/src/main/java/org/godotengine/godotyoutubeplayer/` into the matching package in the host Godot Android custom build. The package now includes `WebViewBridge.java`, `AudioPlaybackBridge.java`, and `AudioPlaybackService.java`.
2. Merge the permissions and `<service>` declaration from `android/manifest/AndroidManifest.audio.xml` into the host app's `AndroidManifest.xml`. Do not replace the host manifest. Android 14+ requires the `FOREGROUND_SERVICE_MEDIA_PLAYBACK` permission and `mediaPlayback` service type for this use case.
3. For remote audio URLs, enable the Android Internet permission. For local `content://` URIs, the app must already have permission to read the URI (for example, a persisted Storage Access Framework grant).
4. On Android 13+, request the `POST_NOTIFICATIONS` runtime permission before playback if you want the media notification visible in the notification drawer. The service can still be subject to Android's foreground-service notification behavior when that permission is denied.
5. Rebuild the custom Android APK after adding the Java source and manifest entries. Build and install the updated GDExtension `.so` for the device ABI as well.

## GDScript API

```gdscript
var audio_player: NativeAudioPlayer

func _ready() -> void:
    audio_player = NativeAudioPlayer.new()
    add_child(audio_player)
    audio_player.playback_state_changed.connect(_on_audio_state_changed)
    audio_player.playback_progress.connect(_on_audio_progress)
    audio_player.playback_error.connect(_on_audio_error)

func play_audio_file() -> void:
    # Use a direct audio file/stream URL or a local URI that the app can read.
    audio_player.play(
        "https://your-domain.example/audio/track.mp3",
        "Track title",
        "Artist name",
        "https://your-domain.example/artwork.jpg"
    )

func _on_audio_state_changed(state: int) -> void:
    # 0 idle, 1 preparing, 2 playing, 3 paused, 4 completed, 5 error
    print("Audio state: ", state)

func _on_audio_progress(position: float, duration: float) -> void:
    print("Audio: ", position, " / ", duration)

func _on_audio_error(message: String) -> void:
    push_error(message)
```

Call `request_notification_permission()` from a user-initiated playback flow on Android 13+; the demo does this before starting a track. Controls: `pause()`, `resume()`, `stop()`, `seek(seconds)`, and `set_volume(0.0 .. 1.0)`. The Android foreground service publishes a system media session and media notification with play/pause and stop actions. Background and lock-screen behavior must still be verified on the target device and Android version.

## Limitations

- Android backend only in this milestone; other platforms report unsupported.
- Playback depends on Android `MediaPlayer` supported containers/codecs and the server's range/streaming behavior.
- Artwork metadata is published to the Android media session as a URI. Device/system UI artwork rendering depends on the Android media client.
- A direct URI must point to an audio resource, not a YouTube watch page or video page.
