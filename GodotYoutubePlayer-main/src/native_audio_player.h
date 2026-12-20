#ifndef GODOT_NATIVE_AUDIO_PLAYER_H
#define GODOT_NATIVE_AUDIO_PLAYER_H

#include <godot_cpp/classes/node.hpp>
#include <godot_cpp/variant/array.hpp>
#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/string.hpp>
#include <godot_cpp/variant/variant.hpp>

namespace godot {

/**
 * Android native audio player for direct audio URIs that the app is allowed to play.
 * This is intentionally separate from YouTubePlayer: it does not extract audio
 * from YouTube pages or embedded videos.
 */
class NativeAudioPlayer : public Node {
    GDCLASS(NativeAudioPlayer, Node)

private:
    Variant java_wrapper;
    Variant activity;
    Variant audio_bridge;
    bool bridge_checked = false;
    bool bridge_available = false;
    double poll_accumulator = 0.0;
    int playback_state = -1; // -1 unknown, 0 idle, 1 preparing, 2 playing, 3 paused, 4 completed, 5 error
    double playback_position = 0.0;
    double playback_duration = 0.0;
    String last_error;

    bool _ensure_bridge(String &r_error);
    String _get_snapshot() const;
    bool _call_boolean_method(const StringName &p_method, const Array &p_args = Array());
    void _poll_snapshot();

protected:
    static void _bind_methods();

public:
    NativeAudioPlayer();
    ~NativeAudioPlayer() = default;

    void _process(double p_delta) override;

    bool is_available();
    bool request_notification_permission();
    bool play(const String &p_uri, const String &p_title = "", const String &p_artist = "", const String &p_artwork_uri = "");
    void pause();
    void resume();
    void stop();
    void seek(double p_seconds);
    void set_volume(double p_volume);

    int get_playback_state() const;
    double get_current_position() const;
    double get_duration() const;
    String get_last_error() const;
    Dictionary get_diagnostics();
};

} // namespace godot

#endif
