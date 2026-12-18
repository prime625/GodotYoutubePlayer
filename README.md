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
