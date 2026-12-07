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
