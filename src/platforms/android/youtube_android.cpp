#include "youtube_android.h"

#include <godot_cpp/classes/engine.hpp>
#include <godot_cpp/variant/utility_functions.hpp>
#include <cmath>

using namespace godot;

namespace {
Object *as_object(const Variant &v) { return v.get_type() == Variant::OBJECT ? (Object *)v : nullptr; }
String java_exception(Object *wrapper) {
    if (!wrapper) return "JavaClassWrapper is unavailable.";
    Variant ex = wrapper->call("get_exception");
    Object *ex_obj = as_object(ex);
    if (!ex_obj) return "";
    Variant msg = ex_obj->call("toString");
    return msg.stringify();
}
void clear_exception(Object *wrapper) { if (wrapper) wrapper->call("get_exception"); }
}

namespace godot {

bool youtube_android_is_available() {
#ifdef ANDROID_ENABLED
    Engine *e = Engine::get_singleton();
    return e->has_singleton("JavaClassWrapper") && e->has_singleton("AndroidRuntime");
#else
    return false;
#endif
}

Dictionary youtube_android_create_webview(Control *, Variant &activity, Variant &java_wrapper, Variant &decor_view, Variant &web_view, Variant &layout_params) {
    Dictionary out; out["ok"] = false;
#ifndef ANDROID_ENABLED
    out["error"] = "Android backend only."; return out;
#else
    Engine *engine = Engine::get_singleton();
    if (!engine->has_singleton("JavaClassWrapper") || !engine->has_singleton("AndroidRuntime")) {
        out["error"] = "AndroidRuntime or JavaClassWrapper singleton is missing."; return out;
    }
    Object *runtime = engine->get_singleton("AndroidRuntime");
    Object *wrapper = engine->get_singleton("JavaClassWrapper");
    java_wrapper = wrapper;
    activity = runtime->call("getActivity");
    String err = java_exception(wrapper);
    Object *act = as_object(activity);
    if (!err.is_empty() || !act) { out["error"] = "Could not obtain Android Activity. " + err; return out; }

    // WebView data directories are process-exclusive. A fixed suffix is NOT
    // sufficient: the Godot Android Editor and its :GodotGame process can both
    // load this extension, so each process must receive a different suffix.
    // Obtain the PID without touching android.webkit, then set the suffix before
    // constructing a WebView or calling any WebView instance methods.
    Variant process_class_v = wrapper->call("wrap", String("android.os.Process"));
    err = java_exception(wrapper);
    Object *process_class = as_object(process_class_v);
    if (!err.is_empty() || !process_class) {
        out["error"] = "Could not access android.os.Process: " + err;
        return out;
    }
    Variant pid_value = process_class->call("myPid");
    err = java_exception(wrapper);
    if (!err.is_empty()) {
        out["error"] = "Could not obtain Android process ID: " + err;
        return out;
    }
    const int64_t pid = (int64_t)pid_value;
    const String data_suffix = String("gyp_") + itos(pid);

    Variant webview_class_v = wrapper->call("wrap", String("android.webkit.WebView"));
    err = java_exception(wrapper);
    Object *webview_class = as_object(webview_class_v);
    if (!err.is_empty() || !webview_class) {
        out["error"] = "Could not wrap android.webkit.WebView: " + err;
        return out;
    }

    // Android 9+ requires this to happen before WebView is initialized in this
    // process. The PID suffix prevents the editor and game processes from
    // competing for the same WebView data directory.
    webview_class->call("setDataDirectorySuffix", data_suffix);
    err = java_exception(wrapper);
    if (!err.is_empty()) {
        out["error"] = "Could not set WebView data directory suffix '" + data_suffix +
            "'. This must run before any WebView initialization in this process; Android 9 (API 28)+ is required. " + err;
        return out;
    }

    web_view = webview_class->call("WebView", activity);
    err = java_exception(wrapper);
    Object *wv = as_object(web_view);
    if (!err.is_empty() || !wv) { out["error"] = "Could not construct WebView. " + err; return out; }

    Variant settings = wv->call("getSettings");
    Object *ws = as_object(settings);
    if (ws) {
        ws->call("setJavaScriptEnabled", true); clear_exception(wrapper);
        ws->call("setDomStorageEnabled", true); clear_exception(wrapper);
        ws->call("setMediaPlaybackRequiresUserGesture", true); clear_exception(wrapper);
        ws->call("setLoadWithOverviewMode", true); clear_exception(wrapper);
        ws->call("setUseWideViewPort", true); clear_exception(wrapper);
    }
    wv->call("setBackgroundColor", (int32_t)0xFF000000); clear_exception(wrapper);
    wv->call("setFocusable", true); clear_exception(wrapper);
    wv->call("setFocusableInTouchMode", true); clear_exception(wrapper);

    Variant window = act->call("getWindow");
    Object *win = as_object(window);
    if (!win) { out["error"] = "Activity.getWindow() returned null."; return out; }
    decor_view = win->call("getDecorView");
    Object *decor = as_object(decor_view);
    if (!decor) { out["error"] = "Window.getDecorView() returned null."; return out; }

    Variant flp_class_v = wrapper->call("wrap", String("android.view.ViewGroup$LayoutParams"));
    clear_exception(wrapper);
    Object *flp_class = as_object(flp_class_v);
    if (!flp_class) { out["error"] = "Could not wrap android.view.ViewGroup.LayoutParams."; return out; }
    layout_params = flp_class->call("LayoutParams", 1, 1);
    err = java_exception(wrapper);
    Object *lp = as_object(layout_params);
    if (!err.is_empty() || !lp) { out["error"] = "Could not create android.view.ViewGroup.LayoutParams. " + err; return out; }
    decor->call("addView", web_view, layout_params);
    err = java_exception(wrapper);
    if (!err.is_empty()) { out["error"] = "Could not attach WebView to Android view hierarchy. " + err; return out; }
    wv->call("setVisibility", 0); clear_exception(wrapper);
    out["ok"] = true;
    return out;
#endif
}

void youtube_android_remove_webview(const Variant &decor_view, const Variant &web_view) {
#ifdef ANDROID_ENABLED
    Object *decor = as_object(decor_view); Object *wv = as_object(web_view);
    if (decor && wv) { decor->call("removeView", web_view); }
#endif
}

void youtube_android_set_rect(const Rect2 &r, const Vector2 &vp_size, const Variant &java_wrapper, const Variant &, const Variant &web_view, Variant &layout_params, bool visible) {
#ifdef ANDROID_ENABLED
    Object *wv = as_object(web_view); if (!wv) return;
    if (vp_size.x <= 0 || vp_size.y <= 0) return;
    // Godot logical viewport coordinates are scaled to the Android physical display.
    Object *runtime = Engine::get_singleton()->get_singleton("AndroidRuntime");
    Variant activity = runtime ? runtime->call("getActivity") : Variant();
    Object *act = as_object(activity);
    Variant win = act ? act->call("getWindow") : Variant();
    Object *window = as_object(win);
    Variant decor_v = window ? window->call("getDecorView") : Variant();
    Object *decor = as_object(decor_v);
    if (!decor) return;
    double sx = (double)decor->call("getWidth") / vp_size.x;
    double sy = (double)decor->call("getHeight") / vp_size.y;
    int x = (int)std::lround(r.position.x * sx);
    int y = (int)std::lround(r.position.y * sy);
    int w = MAX(1, (int)std::lround(r.size.x * sx));
    int h = MAX(1, (int)std::lround(r.size.y * sy));
    Object *wrapper = as_object(java_wrapper);
    if (wrapper) {
        Variant params_class_v = wrapper->call("wrap", String("android.view.ViewGroup$LayoutParams"));
        clear_exception(wrapper);
        Object *params_class = as_object(params_class_v);
        if (params_class) {
            layout_params = params_class->call("LayoutParams", w, h);
            clear_exception(wrapper);
            if (as_object(layout_params)) wv->call("setLayoutParams", layout_params);
        }
    }
    wv->call("setX", (double)x);
    wv->call("setY", (double)y);
    wv->call("setVisibility", visible ? 0 : 8);
#endif
}

String youtube_android_make_embed_html(const String &video_id) {
    String safe_id = video_id.replace("&", "").replace("\"", "").replace("'", "").replace("<", "").replace(">", "");
    return String("<!doctype html><html><head><meta name='viewport' content='width=device-width,initial-scale=1,maximum-scale=1,user-scalable=no'>") +
        "<style>html,body,#player{margin:0;padding:0;width:100%;height:100%;overflow:hidden;background:#000}</style></head><body>" +
        "<div id='player'></div><script>var ytPlayer;function onYouTubeIframeAPIReady(){ytPlayer=new YT.Player('player',{width:'100%',height:'100%',videoId:'" + safe_id +
        "',playerVars:{playsinline:1,controls:1,rel:0,fs:0,enablejsapi:1},events:{}});}</script>" +
        "<script src='https://www.youtube.com/iframe_api'></script></body></html>";
}

void youtube_android_load_html(const Variant &java_wrapper, const Variant &web_view, const String &html) {
#ifdef ANDROID_ENABLED
    Object *wv = as_object(web_view); if (!wv) return;
    wv->call("loadDataWithBaseURL", String("https://www.youtube.com"), html, String("text/html"), String("UTF-8"), Variant());
    Object *wrapper = as_object(java_wrapper); clear_exception(wrapper);
#endif
}

void youtube_android_eval_javascript(const Variant &java_wrapper, const Variant &web_view, const String &script) {
#ifdef ANDROID_ENABLED
    Object *wv = as_object(web_view); if (!wv) return;
    // ValueCallback is optional for evaluateJavascript; null is intentional.
    wv->call("evaluateJavascript", script, Variant());
    clear_exception(as_object(java_wrapper));
#endif
}

} // namespace godot
