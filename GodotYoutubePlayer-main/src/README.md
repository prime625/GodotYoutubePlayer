# GodotYouTubePlayer native source

The native extension registers the `YouTubePlayer` Control class.

- Android: C++ GDExtension plus `android/src/main/java/org/godotengine/godotyoutubeplayer/WebViewBridge.java`, compiled into the host APK through a custom Android build. The bridge is source-only; no AAR is required.
- iOS: Objective-C++ backend using `WKWebView` and `WKScriptMessageHandler`.
- Both platforms use the official YouTube IFrame Player API for embedded playback and status reporting. The extension does not extract or download YouTube media.

## Playback API

`YouTubePlayer` provides `load_video(video_id)`, `play()`, `pause()`, `seek(seconds)`, `set_volume(volume)`, `mute()`, `unmute()`, and `set_player_visible(visible)`.

Runtime information is available through `is_player_ready()`, `get_playback_state()`, `get_current_time()`, `get_duration()`, and `get_diagnostics()`. Signals include `playback_ready(duration)`, `playback_state_changed(state)`, `playback_progress(current_time, duration)`, and `playback_error(code, message)`.

YouTube player states follow the IFrame API values: `-1` unstarted, `0` ended, `1` playing, `2` paused, `3` buffering, and `5` cued. Duration may remain `0` until the video's metadata has loaded, so consumers should continue listening to `playback_progress` for refreshed values.

The native WebView is an overlay positioned to match the Control's global rectangle; it is not rendered into a Godot texture. It must remain visible during YouTube playback. The extension pauses playback when the Control hides, leaves the scene tree, or the application is backgrounded.

Build requirements and platform packaging steps are documented in the repository README and GitHub Actions workflows. Android device/ABI tests and iOS device validation are still required before production release.

## NativeAudioPlayer

`NativeAudioPlayer` is a separate Android-only GDExtension node for direct audio URIs and app-authorized local media URIs. It delegates playback to `AudioPlaybackService.java`, which manages `MediaPlayer`, Android audio focus, a foreground media-playback service, `MediaSession`, and its notification. `AudioPlaybackBridge.java` is the JavaClassWrapper entry point.

Its API is `play(uri, title, artist, artwork_uri)`, `pause()`, `resume()`, `stop()`, `seek(seconds)`, `set_volume(0.0..1.0)`, `request_notification_permission()`, and the playback-state/progress getters and signals. It does not extract or play audio from YouTube page URLs. Android manifest merge requirements are documented in `../android/AUDIO_PLAYER_SETUP.md`.
