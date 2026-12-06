#include "youtube_player.h"
#include "platforms/android/youtube_android.h"

#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/classes/engine.hpp>
#include <godot_cpp/classes/viewport.hpp>
#include <godot_cpp/variant/callable.hpp>

using namespace godot;

YouTubePlayer::YouTubePlayer() {
    set_process(true);
    set_clip_contents(true);
}

YouTubePlayer::~YouTubePlayer() = default;

void YouTubePlayer::_bind_methods() {
    ClassDB::bind_method(D_METHOD("is_available"), &YouTubePlayer::is_available);
    ClassDB::bind_method(D_METHOD("load_video", "video_id"), &YouTubePlayer::load_video);
    ClassDB::bind_method(D_METHOD("play"), &YouTubePlayer::play);
    ClassDB::bind_method(D_METHOD("pause"), &YouTubePlayer::pause);
    ClassDB::bind_method(D_METHOD("seek", "seconds"), &YouTubePlayer::seek);
    ClassDB::bind_method(D_METHOD("set_volume", "volume"), &YouTubePlayer::set_volume);
    ClassDB::bind_method(D_METHOD("mute"), &YouTubePlayer::mute);
    ClassDB::bind_method(D_METHOD("unmute"), &YouTubePlayer::unmute);
    ClassDB::bind_method(D_METHOD("set_player_visible", "visible"), &YouTubePlayer::set_player_visible);

    ClassDB::bind_method(D_METHOD("_android_create_view"), &YouTubePlayer::_android_create_view);
    ClassDB::bind_method(D_METHOD("_android_remove_view"), &YouTubePlayer::_android_remove_view);
    ClassDB::bind_method(D_METHOD("_android_sync_rect", "rect", "viewport_size", "visible"), &YouTubePlayer::_android_sync_rect);
    ClassDB::bind_method(D_METHOD("_android_load_video", "video_id"), &YouTubePlayer::_android_load_video);
    ClassDB::bind_method(D_METHOD("_android_run_javascript", "script"), &YouTubePlayer::_android_run_javascript);
    ClassDB::bind_method(D_METHOD("_android_eval_javascript", "script"), &YouTubePlayer::_android_eval_javascript);

    ADD_SIGNAL(MethodInfo("player_created"));
    ADD_SIGNAL(MethodInfo("video_requested", PropertyInfo(Variant::STRING, "video_id")));
    ADD_SIGNAL(MethodInfo("player_error", PropertyInfo(Variant::STRING, "message")));
}

void YouTubePlayer::_notification(int p_what) {
#ifdef ANDROID_ENABLED
    if (p_what == NOTIFICATION_READY) {
        if (!is_available()) {
            call_deferred("emit_signal", StringName("player_error"), String("AndroidRuntime / JavaClassWrapper is unavailable. Run this in an Android export."));
            return;
        }
        _dispatch_to_ui("_android_create_view");
    } else if (p_what == NOTIFICATION_PREDELETE) {
        if (created) {
            _dispatch_to_ui("_android_remove_view");
        }
    }
#endif
}

void YouTubePlayer::_process(double) {
#ifdef ANDROID_ENABLED
    if (created && is_inside_tree()) {
        Rect2 current = get_global_rect();
        if (current != last_rect) {
            last_rect = current;
            Array args;
            args.push_back(current);
            args.push_back(get_viewport()->get_visible_rect().size);
            args.push_back(requested_visible);
            _dispatch_to_ui("_android_sync_rect", args);
        }
    }
#endif
}

bool YouTubePlayer::is_available() const {
#ifdef ANDROID_ENABLED
    return youtube_android_is_available();
#else
    return false;
#endif
}

void YouTubePlayer::_dispatch_to_ui(const StringName &p_method, const Array &p_args) {
#ifdef ANDROID_ENABLED
    if (android_runtime.get_type() == Variant::NIL) {
        Engine *engine = Engine::get_singleton();
        if (!engine->has_singleton("AndroidRuntime")) return;
        android_runtime = engine->get_singleton("AndroidRuntime");
    }
    Object *runtime = android_runtime;
    if (!runtime) return;
    Callable callback(this, p_method);
    for (int i = 0; i < p_args.size(); i++) callback = callback.bind(p_args[i]);
    Variant runnable = runtime->call("createRunnableFromGodotCallable", callback);
    if (activity.get_type() == Variant::NIL) activity = runtime->call("getActivity");
    Object *act = activity;
    if (act && runnable.get_type() == Variant::OBJECT) act->call("runOnUiThread", runnable);
#endif
}

void YouTubePlayer::load_video(const String &p_video_id) {
    String clean = p_video_id.strip_edges();
    if (clean.is_empty()) {
        emit_signal("player_error", "A YouTube video ID is required.");
        return;
    }
    video_id = clean;
    emit_signal("video_requested", video_id);
#ifdef ANDROID_ENABLED
    if (created) {
        Array args; args.push_back(video_id);
        _dispatch_to_ui("_android_load_video", args);
    }
#endif
}

void YouTubePlayer::play() { _android_run_javascript("if(window.ytPlayer && ytPlayer.playVideo) ytPlayer.playVideo();"); }
void YouTubePlayer::pause() { _android_run_javascript("if(window.ytPlayer && ytPlayer.pauseVideo) ytPlayer.pauseVideo();"); }
void YouTubePlayer::seek(double p_seconds) {
    _android_run_javascript("if(window.ytPlayer && ytPlayer.seekTo) ytPlayer.seekTo(" + String::num(MAX(0.0, p_seconds), 3) + ", true);");
}
void YouTubePlayer::set_volume(int p_volume) {
    int volume = CLAMP(p_volume, 0, 100);
    _android_run_javascript("if(window.ytPlayer && ytPlayer.setVolume) ytPlayer.setVolume(" + itos(volume) + ");");
}
void YouTubePlayer::mute() { _android_run_javascript("if(window.ytPlayer && ytPlayer.mute) ytPlayer.mute();"); }
void YouTubePlayer::unmute() { _android_run_javascript("if(window.ytPlayer && ytPlayer.unMute) ytPlayer.unMute();"); }
void YouTubePlayer::set_player_visible(bool p_visible) {
    requested_visible = p_visible;
#ifdef ANDROID_ENABLED
    if (created) {
        Array args; args.push_back(get_global_rect()); args.push_back(get_viewport()->get_visible_rect().size); args.push_back(requested_visible);
        _dispatch_to_ui("_android_sync_rect", args);
    }
#endif
}

void YouTubePlayer::_android_create_view() {
#ifdef ANDROID_ENABLED
    if (created) return;
    Dictionary result = youtube_android_create_webview(this, activity, java_wrapper, decor_view, web_view, frame_layout_params);
    if (!bool(result.get("ok", false))) {
        call_deferred("emit_signal", StringName("player_error"), String(result.get("error", "Could not create Android WebView.")));
        return;
    }
    created = true;
    last_rect = Rect2(-1, -1, -1, -1);
    if (!video_id.is_empty()) _android_load_video(video_id);
    call_deferred("emit_signal", StringName("player_created"));
#endif
}

void YouTubePlayer::_android_remove_view() {
#ifdef ANDROID_ENABLED
    youtube_android_remove_webview(decor_view, web_view);
    web_view = Variant(); decor_view = Variant(); frame_layout_params = Variant();
    created = false; player_ready = false;
#endif
}

void YouTubePlayer::_android_sync_rect(const Rect2 &p_rect, const Vector2 &p_viewport_size, bool p_visible) {
#ifdef ANDROID_ENABLED
    if (web_view.get_type() == Variant::OBJECT) youtube_android_set_rect(p_rect, p_viewport_size, java_wrapper, decor_view, web_view, frame_layout_params, p_visible);
#endif
}

void YouTubePlayer::_android_load_video(const String &p_video_id) {
#ifdef ANDROID_ENABLED
    String html = youtube_android_make_embed_html(p_video_id);
    youtube_android_load_html(java_wrapper, web_view, html);
#endif
}

void YouTubePlayer::_android_run_javascript(const String &p_script) {
#ifdef ANDROID_ENABLED
    if (created) { Array args; args.push_back(p_script); _dispatch_to_ui("_android_eval_javascript", args); }
#endif
}

void YouTubePlayer::_android_eval_javascript(const String &p_script) {
#ifdef ANDROID_ENABLED
    youtube_android_eval_javascript(java_wrapper, web_view, p_script);
#endif
}
