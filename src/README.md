# GodotYouTubePlayer — Android milestone 0.1

This first source milestone is an Android-only GDExtension based on the native GDExtension layout/build workflow in GodotGalleryBridge.

- Native extension output: `libgodot_youtube_player.so`
- No AAR or custom Java plugin is included.
- Android WebView is created through Godot's built-in `AndroidRuntime` and `JavaClassWrapper` APIs.
- Playback uses the official YouTube IFrame Player API.

The WebView is an Android native overlay positioned to match the Control's global rectangle. It is not a texture rendered by Godot. Therefore it sits above Godot's rendering surface; put custom controls outside the video rectangle in this milestone. Native overlay clipping, viewport scaling and touch routing still need device validation.

Build requires the matching `godot-cpp` branch/revision and Android NDK. The GitHub workflow uses godot-cpp 10.0.0-stable and NDK 28.1.13356709, matching the supplied GalleryBridge workflow.