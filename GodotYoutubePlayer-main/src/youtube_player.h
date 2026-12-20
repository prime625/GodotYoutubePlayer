#ifndef GODOT_YOUTUBE_PLAYER_H
#define GODOT_YOUTUBE_PLAYER_H

#include <godot_cpp/classes/control.hpp>
#include <godot_cpp/variant/array.hpp>
#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/rect2.hpp>
#include <godot_cpp/variant/vector2.hpp>
#include <godot_cpp/variant/string.hpp>
#include <godot_cpp/variant/variant.hpp>

namespace godot {

class YouTubePlayer : public Control {
    GDCLASS(YouTubePlayer, Control)

private:
    String video_id;
    bool created = false;
    bool player_ready = false;
    int playback_state = -2; // -2 = no snapshot received; YouTube states are -1, 0..5.
    double playback_current_time = 0.0;
    double playback_duration = 0.0;
    double playback_poll_accumulator = 0.0;
    double playback_progress_accumulator = 0.0;
    int last_reported_error_code = 0;
    Rect2 last_rect;
    Vector2 last_viewport_size;
    // Store the latest layout on the Godot thread, then let the Android UI
    // callback read it. This avoids marshalling Rect2 through Callable.bind().
    Rect2 pending_android_rect;
    Vector2 pending_android_viewport_size;
    Variant activity;
    Variant java_wrapper;
    Variant android_runtime;
    Variant decor_view;
    Variant web_view;
    Variant frame_layout_params;
    void *ios_web_view = nullptr;

    void _android_create_view();
    void _android_remove_view();
    void _android_pause_view();
    void _android_resume_view();
    void _android_apply_pending_rect();
    void _android_load_video(const String &p_video_id);
    void _android_run_javascript(const String &p_script);
    void _android_eval_javascript(const String &p_script);
    bool requested_visible = true;
    bool pending_android_visible = true;
    bool last_applied_visible = false;
    void _dispatch_to_ui(const StringName &p_method, const Array &p_args = Array());
    void _debug(const String &p_message);
    void _poll_playback_status();
    void _reset_playback_status();

protected:
    static void _bind_methods();
    void _notification(int p_what);

public:
    // Must be public: godot-cpp binds this virtual through a generated thunk.
    void _process(double p_delta) override;
    YouTubePlayer();
    ~YouTubePlayer();

    bool is_available() const;
    String get_platform_name() const;
    Dictionary get_diagnostics() const;
    int get_playback_state() const;
    double get_current_time() const;
    double get_duration() const;
    bool is_player_ready() const;
    void load_video(const String &p_video_id);
    void play();
    void pause();
    void seek(double p_seconds);
    void set_volume(int p_volume);
    void mute();
    void unmute();
    void set_player_visible(bool p_visible);
};

} // namespace godot
#endif
