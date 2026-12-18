#include "youtube_player.h"
#include "platforms/android/youtube_android.h"
#ifdef IOS_ENABLED
#include "platforms/ios/youtube_ios.h"
#endif

#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/classes/engine.hpp>
#include <godot_cpp/classes/viewport.hpp>
#include <godot_cpp/variant/callable.hpp>
#include <godot_cpp/variant/packed_string_array.hpp>

using namespace godot;

YouTubePlayer::YouTubePlayer() {
    set_process(true);
    set_clip_contents(true);
}

YouTubePlayer::~YouTubePlayer() = default;

void YouTubePlayer::_bind_methods() {
    ClassDB::bind_method(D_METHOD("is_available"), &YouTubePlayer::is_available);
    ClassDB::bind_method(D_METHOD("get_platform_name"), &YouTubePlayer::get_platform_name);
    ClassDB::bind_method(D_METHOD("get_diagnostics"), &YouTubePlayer::get_diagnostics);
    ClassDB::bind_method(D_METHOD("get_playback_state"), &YouTubePlayer::get_playback_state);
    ClassDB::bind_method(D_METHOD("get_current_time"), &YouTubePlayer::get_current_time);
    ClassDB::bind_method(D_METHOD("get_duration"), &YouTubePlayer::get_duration);
    ClassDB::bind_method(D_METHOD("is_player_ready"), &YouTubePlayer::is_player_ready);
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
    ADD_SIGNAL(MethodInfo("playback_ready", PropertyInfo(Variant::FLOAT, "duration")));
    ADD_SIGNAL(MethodInfo("playback_state_changed", PropertyInfo(Variant::INT, "state")));
    ADD_SIGNAL(MethodInfo("playback_progress",
            PropertyInfo(Variant::FLOAT, "current_time"),
            PropertyInfo(Variant::FLOAT, "duration")));
    ADD_SIGNAL(MethodInfo("playback_error",
            PropertyInfo(Variant::INT, "code"),
            PropertyInfo(Variant::STRING, "message")));
}

void YouTubePlayer::_notification(int p_what) {
    if (p_what == NOTIFICATION_READY) {
#ifdef ANDROID_ENABLED
        if (!is_available()) {
            const String message = "Android player prerequisites are missing. Call get_diagnostics() for details; confirm the WebViewBridge.java class is compiled into the Android app.";
            call_deferred("emit_signal", StringName("player_error"), message);
            return;
        }
        _dispatch_to_ui("_android_create_view");
#elif defined(IOS_ENABLED)
        String error;
        ios_web_view = youtube_ios_create_webview(error);
        if (!ios_web_view) {
            call_deferred("emit_signal", StringName("player_error"), error);
            return;
        }
        created = true;
        last_rect = Rect2(-1, -1, -1, -1);
        last_viewport_size = Vector2(-1, -1);
        if (!video_id.is_empty()) youtube_ios_load_video(ios_web_view, video_id);
        call_deferred("emit_signal", StringName("player_created"));
#endif
    } else if (p_what == NOTIFICATION_APPLICATION_PAUSED) {
#ifdef ANDROID_ENABLED
        if (created) _dispatch_to_ui("_android_pause_view");
#elif defined(IOS_ENABLED)
        if (created) youtube_ios_pause(ios_web_view);
#endif
    } else if (p_what == NOTIFICATION_APPLICATION_RESUMED) {
#ifdef ANDROID_ENABLED
        if (created) {
            _dispatch_to_ui("_android_resume_view");
            last_rect = Rect2(-1, -1, -1, -1);
            last_viewport_size = Vector2(-1, -1);
            last_applied_visible = false;
        }
#elif defined(IOS_ENABLED)
        if (created) {
            youtube_ios_resume(ios_web_view);
            last_rect = Rect2(-1, -1, -1, -1);
            last_viewport_size = Vector2(-1, -1);
            last_applied_visible = false;
        }
#endif
    } else if (p_what == NOTIFICATION_EXIT_TREE) {
        // A native WebView is a sibling/overlay of Godot's rendered content.
        // Explicitly hide it when this Control leaves the scene tree.
        if (created) {
            pause();
#ifdef ANDROID_ENABLED
            pending_android_rect = last_rect;
            pending_android_viewport_size = last_viewport_size;
            pending_android_visible = false;
            _dispatch_to_ui("_android_apply_pending_rect");
#elif defined(IOS_ENABLED)
            youtube_ios_set_rect(ios_web_view, last_rect, last_viewport_size, false);
#endif
            last_applied_visible = false;
        }
    } else if (p_what == NOTIFICATION_PREDELETE) {
#ifdef ANDROID_ENABLED
        // Java's remove() method safely transfers cleanup to Android's UI thread.
        if (created) youtube_android_remove_webview(activity, java_wrapper, decor_view, web_view);
        web_view = Variant();
        created = false;
        player_ready = false;
        _reset_playback_status();
#elif defined(IOS_ENABLED)
        if (ios_web_view) youtube_ios_remove_webview(ios_web_view);
        ios_web_view = nullptr;
        created = false;
        player_ready = false;
        _reset_playback_status();
#endif
    }
}

void YouTubePlayer::_process(double p_delta) {
#if defined(ANDROID_ENABLED) || defined(IOS_ENABLED)
    if (created) {
        playback_poll_accumulator += p_delta;
        if (playback_poll_accumulator >= 0.25) {
            playback_poll_accumulator = 0.0;
            _poll_playback_status();
        }
    }
    if (created && is_inside_tree()) {
        const Rect2 current = get_global_rect();
        const Vector2 current_viewport_size = get_viewport()->get_visible_rect().size;
        const bool effective_visible = requested_visible && is_visible_in_tree()
                && current.size.x > 0.0 && current.size.y > 0.0;
        if (current != last_rect || current_viewport_size != last_viewport_size
                || effective_visible != last_applied_visible) {
            if (last_applied_visible && !effective_visible) pause();
            last_rect = current;
            last_viewport_size = current_viewport_size;
            last_applied_visible = effective_visible;
#ifdef ANDROID_ENABLED
            pending_android_rect = current;
            pending_android_viewport_size = current_viewport_size;
            pending_android_visible = effective_visible;
            _dispatch_to_ui("_android_apply_pending_rect");
#elif defined(IOS_ENABLED)
            youtube_ios_set_rect(ios_web_view, current, current_viewport_size, effective_visible);
#endif
        }
    }
#endif
}

bool YouTubePlayer::is_available() const {
#ifdef ANDROID_ENABLED
    return youtube_android_is_available();
#elif defined(IOS_ENABLED)
    return true;
#else
    return false;
#endif
}

String YouTubePlayer::get_platform_name() const {
#ifdef ANDROID_ENABLED
    return "Android";
#elif defined(IOS_ENABLED)
    return "iOS";
#else
    return "Unsupported";
#endif
}

Dictionary YouTubePlayer::get_diagnostics() const {
    Dictionary diagnostics;
    diagnostics["extension_instance"] = true;
    diagnostics["platform"] = get_platform_name();
    diagnostics["platform_supported"] = false;
    diagnostics["webview_created"] = created;

#ifdef ANDROID_ENABLED
    diagnostics["platform_supported"] = true;
    const Dictionary android = youtube_android_get_diagnostics();
    diagnostics["android_runtime_singleton"] = android.get("android_runtime_singleton", false);
    diagnostics["java_class_wrapper_singleton"] = android.get("java_class_wrapper_singleton", false);
    diagnostics["webview_bridge_class"] = android.get("webview_bridge_class", false);
    diagnostics["webview_bridge_error"] = android.get("webview_bridge_error", "");
#elif defined(IOS_ENABLED)
    diagnostics["platform_supported"] = true;
    diagnostics["ios_webkit_backend_compiled"] = true;
#endif

    diagnostics["available"] = is_available();
    diagnostics["player_ready"] = player_ready;
    diagnostics["playback_state"] = playback_state;
    diagnostics["current_time"] = playback_current_time;
    diagnostics["duration"] = playback_duration;
    return diagnostics;
}

int YouTubePlayer::get_playback_state() const { return playback_state; }
double YouTubePlayer::get_current_time() const { return playback_current_time; }
double YouTubePlayer::get_duration() const { return playback_duration; }
bool YouTubePlayer::is_player_ready() const { return player_ready; }

void YouTubePlayer::_reset_playback_status() {
    player_ready = false;
    playback_state = -2;
    playback_current_time = 0.0;
    playback_duration = 0.0;
    playback_poll_accumulator = 0.0;
    playback_progress_accumulator = 0.0;
    last_reported_error_code = 0;
}

void YouTubePlayer::_poll_playback_status() {
    String snapshot;
#ifdef ANDROID_ENABLED
    snapshot = youtube_android_get_playback_snapshot(java_wrapper, web_view);
#elif defined(IOS_ENABLED)
    snapshot = youtube_ios_get_playback_snapshot(ios_web_view);
#endif
    if (snapshot.is_empty()) return;

    // The platform bridge returns a compact, delimiter-separated snapshot:
    // state|current|duration|volume|muted|error-code|ready|encoded-error-message
    const PackedStringArray fields = snapshot.split("|", true);
    if (fields.size() < 8) return;

    const int next_state = fields[0].to_int();
    const double next_current = MAX(0.0, fields[1].to_float());
    const double next_duration = MAX(0.0, fields[2].to_float());
    const int error_code = fields[5].to_int();
    const bool ready = fields[6] == "1";

    if (next_state != -2 && next_state != playback_state) {
        playback_state = next_state;
        emit_signal("playback_state_changed", playback_state);
    }

    if (ready && !player_ready) {
        player_ready = true;
        emit_signal("playback_ready", next_duration);
    }

    playback_current_time = next_current;
    playback_duration = next_duration;
    playback_progress_accumulator += 0.25;
    if (player_ready && playback_progress_accumulator >= 0.5) {
        playback_progress_accumulator = 0.0;
        emit_signal("playback_progress", playback_current_time, playback_duration);
    }

    if (error_code != 0 && error_code != last_reported_error_code) {
        last_reported_error_code = error_code;
        String message = fields[7] == "-" ? String() : fields[7].uri_decode();
        if (message.is_empty()) {
            switch (error_code) {
                case -3: message = "The embedded player blocked scripted playback. Tap Play inside the YouTube player."; break;
                case -1: message = "The YouTube IFrame Player API failed to load."; break;
                case 2: message = "YouTube rejected the video ID or player parameter."; break;
                case 5: message = "The YouTube HTML5 player encountered an error."; break;
                case 100: message = "The video is unavailable, deleted, or private."; break;
                case 101:
                case 150: message = "The video owner does not allow embedded playback."; break;
                case 153: message = "YouTube did not receive the required embedded-player client identification."; break;
                default: message = "YouTube playback failed with error code " + itos(error_code) + "."; break;
            }
        }
        emit_signal("playback_error", error_code, message);
    }
}

void YouTubePlayer::_debug(const String &p_message) {
    // Kept as a compatibility signal for applications that opt into
    // development diagnostics.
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
    _reset_playback_status();
    emit_signal("video_requested", video_id);
#ifdef ANDROID_ENABLED
    if (created) { Array args; args.push_back(video_id); _dispatch_to_ui("_android_load_video", args); }
#elif defined(IOS_ENABLED)
    if (created) youtube_ios_load_video(ios_web_view, video_id);
#endif
}

void YouTubePlayer::play() {
    const String script = "if(window.ytPlayer){if(ytPlayer.unMute)ytPlayer.unMute();if(ytPlayer.playVideo)ytPlayer.playVideo();}";
#ifdef ANDROID_ENABLED
    _android_run_javascript(script);
#elif defined(IOS_ENABLED)
    if (created) youtube_ios_eval_javascript(ios_web_view, script);
#endif
}
void YouTubePlayer::pause() {
#ifdef ANDROID_ENABLED
    _android_run_javascript("if(window.ytPlayer && ytPlayer.pauseVideo) ytPlayer.pauseVideo();");
#elif defined(IOS_ENABLED)
    if (created) youtube_ios_eval_javascript(ios_web_view, "if(window.ytPlayer && ytPlayer.pauseVideo) ytPlayer.pauseVideo();");
#endif
}
void YouTubePlayer::seek(double p_seconds) {
    const String script = "if(window.ytPlayer && ytPlayer.seekTo) ytPlayer.seekTo(" + String::num(MAX(0.0, p_seconds), 3) + ", true);";
#ifdef ANDROID_ENABLED
    _android_run_javascript(script);
#elif defined(IOS_ENABLED)
    if (created) youtube_ios_eval_javascript(ios_web_view, script);
#endif
}
void YouTubePlayer::set_volume(int p_volume) {
    const int volume = CLAMP(p_volume, 0, 100);
    const String script = "if(window.ytPlayer && ytPlayer.setVolume) ytPlayer.setVolume(" + itos(volume) + ");";
#ifdef ANDROID_ENABLED
    _android_run_javascript(script);
#elif defined(IOS_ENABLED)
    if (created) youtube_ios_eval_javascript(ios_web_view, script);
#endif
}
void YouTubePlayer::mute() {
#ifdef ANDROID_ENABLED
    _android_run_javascript("if(window.ytPlayer && ytPlayer.mute) ytPlayer.mute();");
#elif defined(IOS_ENABLED)
    if (created) youtube_ios_eval_javascript(ios_web_view, "if(window.ytPlayer && ytPlayer.mute) ytPlayer.mute();");
#endif
}
void YouTubePlayer::unmute() {
#ifdef ANDROID_ENABLED
    _android_run_javascript("if(window.ytPlayer && ytPlayer.unMute) ytPlayer.unMute();");
#elif defined(IOS_ENABLED)
    if (created) youtube_ios_eval_javascript(ios_web_view, "if(window.ytPlayer && ytPlayer.unMute) ytPlayer.unMute();");
#endif
}
void YouTubePlayer::set_player_visible(bool p_visible) {
    // Never leave audio playing after an application hides the embedded
    // YouTube player. Callers can show it again and resume explicitly.
    if (!p_visible && created) pause();
    requested_visible = p_visible;
#ifdef ANDROID_ENABLED
    if (created && is_inside_tree()) {
        pending_android_rect = get_global_rect();
        pending_android_viewport_size = get_viewport()->get_visible_rect().size;
        pending_android_visible = requested_visible && is_visible_in_tree()
                && pending_android_rect.size.x > 0.0 && pending_android_rect.size.y > 0.0;
        last_applied_visible = pending_android_visible;
        _dispatch_to_ui("_android_apply_pending_rect");
    }
#elif defined(IOS_ENABLED)
    if (created && is_inside_tree()) {
        last_rect = get_global_rect();
        last_viewport_size = get_viewport()->get_visible_rect().size;
        last_applied_visible = requested_visible && is_visible_in_tree();
        youtube_ios_set_rect(ios_web_view, last_rect, last_viewport_size, last_applied_visible);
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
    last_rect = Rect2(-1, -1, -1, -1);
    last_viewport_size = Vector2(-1, -1);
    if (!video_id.is_empty()) _android_load_video(video_id);
    call_deferred("emit_signal", StringName("player_created"));
#endif
}

void YouTubePlayer::_android_remove_view() {
#ifdef ANDROID_ENABLED
    youtube_android_remove_webview(activity, java_wrapper, decor_view, web_view);
    web_view = Variant(); decor_view = Variant(); frame_layout_params = Variant();
    created = false; player_ready = false;
#endif
}


void YouTubePlayer::_android_pause_view() {
#ifdef ANDROID_ENABLED
    if (web_view.get_type() == Variant::OBJECT) {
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
    const bool visible = pending_android_visible;
    if (web_view.get_type() == Variant::OBJECT) {
        const String result = youtube_android_set_rect(rect, viewport_size, java_wrapper,
                decor_view, web_view, frame_layout_params, visible);
        if (result.begins_with("RECT SYNC failed") || result.begins_with("RECT SYNC skipped")) {
            call_deferred("emit_signal", StringName("player_error"), result);
        }
    }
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
