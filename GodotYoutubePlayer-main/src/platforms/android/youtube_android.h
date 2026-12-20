#ifndef GODOT_YOUTUBE_ANDROID_H
#define GODOT_YOUTUBE_ANDROID_H

#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/rect2.hpp>
#include <godot_cpp/variant/vector2.hpp>
#include <godot_cpp/variant/string.hpp>
#include <godot_cpp/variant/variant.hpp>

namespace godot {
class Control;
bool youtube_android_is_available();
Dictionary youtube_android_get_diagnostics();
Dictionary youtube_android_create_webview(Control *p_control, Variant &r_activity, Variant &r_java_wrapper, Variant &r_decor_view, Variant &r_web_view, Variant &r_layout_params);
void youtube_android_remove_webview(const Variant &p_activity, const Variant &p_java_wrapper,
                                    const Variant &p_decor_view, const Variant &p_web_view);
void youtube_android_pause_webview(const Variant &p_java_wrapper, const Variant &p_web_view);
void youtube_android_resume_webview(const Variant &p_java_wrapper, const Variant &p_web_view);
String youtube_android_set_rect(const Rect2 &p_rect, const Vector2 &p_viewport_size, const Variant &p_java_wrapper, const Variant &p_decor_view, const Variant &p_web_view, Variant &r_layout_params, bool p_visible);
String youtube_android_make_embed_html(const String &p_video_id);
void youtube_android_load_html(const Variant &p_java_wrapper, const Variant &p_web_view, const String &p_html);
void youtube_android_eval_javascript(const Variant &p_java_wrapper, const Variant &p_web_view, const String &p_script);
String youtube_android_get_playback_snapshot(const Variant &p_java_wrapper, const Variant &p_web_view);
}
#endif