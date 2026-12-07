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
    ClassDB::bind_method(D_METHOD("_android_pause_view"), &YouTubePlayer::_android_pause_view);
    ClassDB::bind_method(D_METHOD("_android_resume_view"), &YouTubePlayer::_android_resume_view);
    ClassDB::bind_method(D_METHOD("_android_apply_pending_rect"), &YouTubePlayer::_android_apply_pending_rect);
    ClassDB::bind_method(D_METHOD("_android_load_video", "video_id"), &YouTubePlayer::_android_load_video);
    ClassDB::bind_method(D_METHOD("_android_run_javascript", "script"), &YouTubePlayer::_android_run_javascript);
    ClassDB::bind_method(D_METHOD("_android_eval_javascript", "script"), &YouTubePlayer::_android_eval_javascript);

    ADD_SIGNAL(MethodInfo("player_created"));
    ADD_SIGNAL(MethodInfo("video_requested", PropertyInfo(Variant::STRING, "video_id")));
    ADD_SIGNAL(MethodInfo("player_error", PropertyInfo(Variant::STRING, "message")));
    ADD_SIGNAL(MethodInfo("debug_message", PropertyInfo(Variant::STRING, "message")));
}

void YouTubePlayer::_notification(int p_what) {
    if (p_what == NOTIFICATION_READY) {
        _debug("YouTubePlayer: node is ready.");
#ifdef ANDROID_ENABLED
        _debug("Platform: Android. Checking AndroidRuntime and JavaClassWrapper...");
        if (!is_available()) {
            const String message = "Android bridge unavailable: AndroidRuntime / JavaClassWrapper singleton missing. The Java WebView cannot run in this editor session unless its Android build includes the bridge.";
            _debug(message);
            call_deferred("emit_signal", StringName("player_error"), message);
            return;
        }
        _debug("Android singletons found. Requesting WebView creation on UI thread...");
        _dispatch_to_ui("_android_create_view");
#else
        _debug("Platform: non-Android. Native Android WebView is unavailable in this run.");
        _debug("This is expected when running the project on desktop/editor without an Android export.");
#endif
    } else if (p_what == NOTIFICATION_APPLICATION_PAUSED) {
#ifdef ANDROID_ENABLED
        if (created) _dispatch_to_ui("_android_pause_view");
#endif
    } else if (p_what == NOTIFICATION_APPLICATION_RESUMED) {
#ifdef ANDROID_ENABLED
        if (created) _dispatch_to_ui("_android_resume_view");
#endif
    } else if (p_what == NOTIFICATION_PREDELETE) {
#ifdef ANDROID_ENABLED
        if (created) _dispatch_to_ui("_android_remove_view");
#endif
    }
}

void YouTubePlayer::_process(double p_delta) {
#ifdef ANDROID_ENABLED
    if (created) {
        diagnostic_poll_elapsed += p_delta;
        if (diagnostic_poll_elapsed >= 0.25) {
            diagnostic_poll_elapsed = 0.0;
            String queued = youtube_android_drain_diagnostics(java_wrapper);
            if (!queued.is_empty()) {
                PackedStringArray messages = queued.split("\n");
                for (int i = 0; i < messages.size(); i++) {
                    if (!messages[i].strip_edges().is_empty()) _debug(messages[i]);
                }
            }
        }
    }
    if (created && is_inside_tree()) {
        Rect2 current = get_global_rect();
        Vector2 current_viewport_size = get_viewport()->get_visible_rect().size;
        if (current != last_rect || current_viewport_size != last_viewport_size) {
            last_rect = current;
            last_viewport_size = current_viewport_size;
            pending_android_rect = current;
            pending_android_viewport_size = current_viewport_size;
            Vector2 visible_size = pending_android_viewport_size;
            _debug("WebView layout changed: x=" + String::num(current.position.x) + " y=" + String::num(current.position.y)
                    + " width=" + String::num(current.size.x) + " height=" + String::num(current.size.y)
                    + "; viewport=" + String::num(visible_size.x) + "x" + String::num(visible_size.y));
            _dispatch_to_ui("_android_apply_pending_rect");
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

void YouTubePlayer::_debug(const String &p_message) {
    // Defer so a parent scene can connect in its _ready() before the first
    // child READY notification reaches the visible diagnostic Label.
    call_deferred("emit_signal", StringName("debug_message"), p_message);
}

void YouTubePlayer::_dispatch_to_ui(const StringName &p_method, const Array &p_args) {
#ifdef ANDROID_ENABLED
    if (android_runtime.get_type() == Variant::NIL) {
        Engine *engine = Engine::get_singleton();
        if (!engine->has_singleton("AndroidRuntime")) { _debug("AndroidRuntime singleton is missing; cannot dispatch the requested Android operation."); return; }
        android_runtime = engine->get_singleton("AndroidRuntime");
    }
    Object *runtime = android_runtime;
    if (!runtime) { _debug("AndroidRuntime object is null; cannot dispatch the requested Android operation."); return; }
    Callable callback(this, p_method);
    for (int i = 0; i < p_args.size(); i++) callback = callback.bind(p_args[i]);
    Variant runnable = runtime->call("createRunnableFromGodotCallable", callback);
    if (activity.get_type() == Variant::NIL) activity = runtime->call("getActivity");
    Object *act = activity;
    if (act && runnable.get_type() == Variant::OBJECT) { act->call("runOnUiThread", runnable); }
    else { _debug("Could not schedule the requested Android operation on the UI thread."); }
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

void YouTubePlayer::play() {
    // The user's tap occurs in Godot, not inside WebView. Explicitly unmute
    // before requesting playback so WebView media-gesture policy cannot leave
    // the embedded player muted. Java also disables WebView's gesture gate.
    _android_run_javascript("if(window.ytPlayer){if(ytPlayer.unMute)ytPlayer.unMute();if(ytPlayer.playVideo)ytPlayer.playVideo();}");
}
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
        pending_android_rect = get_global_rect();
        pending_android_viewport_size = get_viewport()->get_visible_rect().size;
        _dispatch_to_ui("_android_apply_pending_rect");
    }
#endif
}

void YouTubePlayer::_android_create_view() {
#ifdef ANDROID_ENABLED
    if (created) return;
    Dictionary result = youtube_android_create_webview(this, activity, java_wrapper, decor_view, web_view, frame_layout_params);
    if (!bool(result.get("ok", false))) {
        String error = String(result.get("error", "Could not create Android WebView."));
        _debug("WebView creation failed: " + error);
        call_deferred("emit_signal", StringName("player_error"), error);
        return;
    }
    created = true;
    diagnostic_poll_elapsed = 0.0;
    _debug("Native WebView created and attached. Java callbacks will be forwarded to the Status label.");
    last_rect = Rect2(-1, -1, -1, -1);
    last_viewport_size = Vector2(-1, -1);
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


void YouTubePlayer::_android_pause_view() {
#ifdef ANDROID_ENABLED
    if (web_view.get_type() == Variant::OBJECT) {
        youtube_android_eval_javascript(java_wrapper, web_view,
            "if(window.ytPlayer && ytPlayer.pauseVideo) ytPlayer.pauseVideo();");
        youtube_android_pause_webview(java_wrapper, web_view);
    }
#endif
}

void YouTubePlayer::_android_resume_view() {
#ifdef ANDROID_ENABLED
    if (web_view.get_type() == Variant::OBJECT) {
        youtube_android_resume_webview(java_wrapper, web_view);
    }
#endif
}

void YouTubePlayer::_android_apply_pending_rect() {
#ifdef ANDROID_ENABLED
    const Rect2 rect = pending_android_rect;
    const Vector2 viewport_size = pending_android_viewport_size;
    const bool visible = requested_visible;
    _debug("Android UI thread applying stored rect: control=" + String::num(rect.position.x) + "," + String::num(rect.position.y)
            + " " + String::num(rect.size.x) + "x" + String::num(rect.size.y)
            + "; viewport=" + String::num(viewport_size.x) + "x" + String::num(viewport_size.y)
            + "; visible=" + (visible ? "true" : "false"));
    if (web_view.get_type() == Variant::OBJECT) {
        _debug(youtube_android_set_rect(rect, viewport_size, java_wrapper, decor_view, web_view, frame_layout_params, visible));
    } else {
        _debug("Android rect sync failed: WebView object is not available.");
    }
#endif
}

void YouTubePlayer::_android_load_video(const String &p_video_id) {
#ifdef ANDROID_ENABLED
    _debug("Preparing YouTube embed HTML for video " + p_video_id + "...");
    String html = youtube_android_make_embed_html(p_video_id);
    youtube_android_load_html(java_wrapper, web_view, html);
    _debug("HTML load request sent. Waiting for WebView navigation and JavaScript console callbacks...");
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
