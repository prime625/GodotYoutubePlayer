# GodotYouTubePlayer

Cross-platform native YouTube embed player for Godot 4.7. Android uses a C++ GDExtension `.so` and source-only Java bridge (no AAR); iOS uses an Objective-C++ WKWebView backend.

## Status

Android 1.0.0 has been validated on a physical Android device. iOS milestone 0.2.0 adds the first WKWebView backend source and an iOS device build workflow. The iOS backend is not yet device-tested; an Apple device or simulator test is still required before declaring iOS support production-ready.

## Install

Copy `addons/youtube_player` into your Godot project after downloading the compiled Android artifact. Add a `YouTubePlayer` node and call `load_video("VIDEO_ID")`.

## Build

Android: use the Android GitHub Actions workflow for all four ABIs. iOS: run `.github/workflows/build-ios.yml` on macOS; it builds the ARM64 device library with Xcode/Apple Clang. The iOS backend uses WKWebView and links UIKit and WebKit.

## Important rendering note

Both backends place a native WebView above the Godot rendering view; the video is not converted into a Godot texture. Place custom Godot controls outside the video rectangle. Native WebView layering means Godot controls cannot reliably draw over the video rectangle.

Playback is through YouTube's official embedded player. It does not download or extract video streams.

## Thumbnail preview

The addon includes `YouTubeThumbnailLoader`, a GDScript helper that accepts a YouTube video URL or 11-character ID. It calls the official YouTube Data API `videos.list` method to read the available thumbnail URLs, downloads the selected thumbnail into memory, and displays it before the existing player opens. It does not download or play the video. The demo now shows the thumbnail first; pressing **Play Video** opens the existing native YouTube player.

Set `youtube_data_api_key` on the demo's `ThumbnailLoader` node. Create a Google Cloud project, enable YouTube Data API v3, and create an API key. Restrict the key to the YouTube Data API and to your Android package/signing certificate (and iOS bundle ID where applicable). For Android exports, enable the Internet permission so `HTTPRequest` can retrieve the thumbnail and WebView can load the embedded player. Display clear YouTube branding next to thumbnail content and follow the current YouTube branding guidelines.

## Mobile runtime diagnostics

The mobile diagnostics milestone adds a runtime test screen to the demo and native inspection methods to `YouTubePlayer`.

The `YouTubePlayer` node exposes `get_platform_name()`, `is_available()`, and `get_diagnostics()`. The demo's **Check Native Mobile Support** button reports whether the native extension instance is running, which platform backend was compiled, whether Android's `AndroidRuntime` and `JavaClassWrapper` singletons are present, and whether the custom `WebViewBridge` Java class can be resolved. `webview_created` becomes true only after the native WebView has actually been created.

These checks are deliberately separate: an Android `.so` can load successfully while the Java bridge is missing from the APK. Also, a created WebView does not by itself prove that YouTube's iframe player has finished loading. For a real Android test, install the packaged addon libraries for the device ABI and compile `WebViewBridge.java` into the host app using Godot's custom Android build. The demo status changes to **Native WebView created** after that native creation signal.

## Mobile build / installation notes

- The source archive does not contain the compiled GDExtension libraries. The Android workflow builds four Android ABIs and packages the `.so` files as a GitHub Actions artifact; install that packaged addon, not only this source archive.
- Android also needs `android/src/main/java/org/godotengine/godotyoutubeplayer/WebViewBridge.java` compiled into the host app using a custom Android build. Merely copying the `.gdextension` file and `.so` does not add that Java class to the APK.
- The current Android `is_available()` check confirms that Godot's Android Java singletons exist; successful creation of the WebView bridge is confirmed by the `player_created` signal. A device test is still required for each target ABI/device.
- The iOS backend is source/build-workflow support in this repository and is not marked as device-validated.

## Playback status and lifecycle (Milestone 3)

The native `YouTubePlayer` now reports the embedded YouTube player's runtime status on Android and iOS. It exposes:

- `playback_ready(duration)` when the IFrame player reports that it is ready.
- `playback_state_changed(state)` when the YouTube playback state changes. State values follow the IFrame API: `-1` unstarted, `0` ended, `1` playing, `2` paused, `3` buffering, and `5` cued.
- `playback_progress(current_time, duration)` at approximately two updates per second while the player is ready.
- `playback_error(code, message)` for IFrame API/player errors and IFrame API script-load failures.
- `get_playback_state()`, `get_current_time()`, `get_duration()`, and `is_player_ready()` for polling the latest native snapshot.

The Android source bridge receives snapshots through a narrowly scoped `@JavascriptInterface` callback. The iOS backend uses a `WKScriptMessageHandler`. Neither backend extracts or downloads YouTube media; status comes from the official embedded IFrame Player API. The demo connects these signals and updates its seek slider and playback status label.

Lifecycle handling pauses playback when the app is backgrounded, when the native player Control leaves the scene tree, or when the native WebView is being hidden. The Android WebView is resumed and its geometry is re-applied when the app returns to the foreground. This avoids continuing audio with a hidden embedded player.

The error signal reports the IFrame API error code and a readable explanation where available. Common IFrame API codes include invalid parameters/video IDs, HTML5 playback errors, unavailable videos, embedding restrictions, and missing embedded-player client identification. Duration may initially be `0` immediately after the ready event until YouTube has loaded the video's metadata; subsequent progress snapshots refresh it. Network-level WebView failures remain available in Android Logcat under the `GodotYouTubePlayer` tag.

These changes have been reviewed in source but still require a fresh Android GitHub Actions build and physical-device validation. The iOS source also requires its macOS build workflow and device testing before iOS can be called production-ready.

## Native Android audio playback (Milestone 4)

A separate `NativeAudioPlayer` GDExtension class now provides native Android playback for direct audio file/stream URIs and local media URIs that the app is authorized to read. It uses Android `MediaPlayer`, a foreground playback service, and the platform `MediaSession` API for notification and lock-screen controls. This is separate from `YouTubePlayer`; it does not turn YouTube videos into audio or extract streams from YouTube pages.

### Android setup required

- Add all Java files under `android/src/main/java/org/godotengine/godotyoutubeplayer/` to the same package in the host app's custom Android build.
- Merge `android/manifest/AndroidManifest.audio.xml` permissions and service declaration into the host Android manifest.
- Rebuild the custom Android APK and install the updated GDExtension library for the target ABI.
- On Android 13+, the user should grant the `POST_NOTIFICATIONS` runtime permission for the media notification to appear in the notification drawer. The demo requests it when the user starts audio playback.

See [`android/AUDIO_PLAYER_SETUP.md`](android/AUDIO_PLAYER_SETUP.md) for integration and GDScript usage. The demo includes a **Play as Audio** panel for testing authorized direct audio URIs.

The first implementation is Android-only and still needs a clean CI build plus physical-device validation. Supported formats depend on the Android device's `MediaPlayer` codecs and the source server's streaming behavior.
