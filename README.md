# GodotYouTubePlayer

Android-first native YouTube embed player for Godot 4.7, built as a C++ GDExtension `.so` without an AAR or custom Java plugin.

## Status

Milestone 0.1 is an initial implementation scaffold. It creates an Android WebView overlay and loads the official YouTube IFrame Player API. It has not yet been compiled or device-tested. In particular, Android view sizing/positioning, lifecycle cleanup, and the `JavaClassWrapper` calls need validation on a real export before this is considered working.

## Install

Copy `addons/youtube_player` into your Godot project after downloading the compiled Android artifact. Add a `YouTubePlayer` node and call `load_video("VIDEO_ID")`.

## Build

Use the included GitHub Actions workflow, or clone the matching `godot-cpp` version into `godot-cpp` and run the SCons Android build for each ABI.

## Important rendering note

The WebView is a native Android view overlaid on top of Godot. It matches the Control rectangle, but it is not a Godot texture. In this first milestone, place custom Godot controls outside the video rectangle. Overlay controls, clipping, rounded corners, touch pass-through and multi-viewport support are future work.

Playback is through YouTube's official embedded player. It does not download or extract video streams.
