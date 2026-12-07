#import "youtube_ios.h"
#import <UIKit/UIKit.h>
#import <WebKit/WebKit.h>
#include <dispatch/dispatch.h>

namespace godot {
namespace {
static UIWindow *gyp_find_host_window() {
    UIApplication *application = UIApplication.sharedApplication;
    if (@available(iOS 13.0, *)) {
        for (UIScene *scene in application.connectedScenes) {
            if (![scene isKindOfClass:[UIWindowScene class]]) continue;
            UIWindowScene *window_scene = (UIWindowScene *)scene;
            for (UIWindow *window in window_scene.windows) if (window.isKeyWindow) return window;
            if (window_scene.windows.count > 0) return window_scene.windows.firstObject;
        }
    }
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wdeprecated-declarations"
    return application.keyWindow;
#pragma clang diagnostic pop
}
static WKWebView *gyp_webview(void *handle) { return handle ? (__bridge WKWebView *)handle : nil; }
static NSString *gyp_nsstring(const String &value) {
    CharString utf8 = value.utf8();
    return [NSString stringWithUTF8String:utf8.get_data()];
}
static String gyp_embed_html(const String &p_video_id) {
    String id = p_video_id.replace("&", "").replace("\"", "").replace("'", "").replace("<", "").replace(">", "");
    return String("<!doctype html><html><head><meta name='viewport' content='width=device-width,initial-scale=1,maximum-scale=1,user-scalable=no'>") +
        "<meta name='referrer' content='strict-origin-when-cross-origin'><style>html,body,#player{margin:0;padding:0;width:100%;height:100%;overflow:hidden;background:#000}</style></head><body>" +
        "<div id='player'></div><script>var ytPlayer;function onYouTubeIframeAPIReady(){ytPlayer=new YT.Player('player',{width:'100%',height:'100%',videoId:'" + id +
        "',playerVars:{playsinline:1,controls:1,rel:0,fs:1,enablejsapi:1},events:{onError:function(e){console.error('GYP YouTube error='+e.data);}}});}</script>" +
        "<script src='https://www.youtube.com/iframe_api'></script></body></html>";
}
}

void *youtube_ios_create_webview(String &r_error) {
    __block WKWebView *created_view = nil;
    __block NSString *error = nil;
    void (^create_block)(void) = ^{
        UIWindow *window = gyp_find_host_window();
        UIView *host = window.rootViewController.view;
        if (!window || !host) { error = @"Could not locate the active Godot iOS host view."; return; }
        WKWebViewConfiguration *configuration = [[WKWebViewConfiguration alloc] init];
        configuration.allowsInlineMediaPlayback = YES;
        if (@available(iOS 10.0, *)) configuration.mediaTypesRequiringUserActionForPlayback = WKAudiovisualMediaTypeNone;
        WKWebView *view = [[WKWebView alloc] initWithFrame:CGRectZero configuration:configuration];
        view.opaque = NO;
        view.backgroundColor = UIColor.blackColor;
        view.scrollView.backgroundColor = UIColor.blackColor;
        view.scrollView.scrollEnabled = NO;
        view.scrollView.contentInsetAdjustmentBehavior = UIScrollViewContentInsetAdjustmentNever;
        [host addSubview:view];
        [host bringSubviewToFront:view];
        created_view = view;
    };
    if (NSThread.isMainThread) create_block(); else dispatch_sync(dispatch_get_main_queue(), create_block);
    if (!created_view) {
        r_error = String::utf8(error ? error.UTF8String : "WKWebView creation failed.");
        return nullptr;
    }
    r_error = String();
    return (__bridge_retained void *)created_view;
}

void youtube_ios_remove_webview(void *handle) {
    if (!handle) return;
    WKWebView *view = gyp_webview(handle);
    void (^remove_block)(void) = ^{ [view stopLoading]; [view loadHTMLString:@"" baseURL:nil]; [view removeFromSuperview]; };
    if (NSThread.isMainThread) remove_block(); else dispatch_sync(dispatch_get_main_queue(), remove_block);
    CFBridgingRelease(handle);
}

void youtube_ios_set_rect(void *handle, const Rect2 &rect, const Vector2 &viewport_size, bool visible) {
    WKWebView *view = gyp_webview(handle);
    if (!view) return;
    const CGRect r = CGRectMake(rect.position.x, rect.position.y, rect.size.x, rect.size.y);
    const CGSize vp = CGSizeMake(viewport_size.x, viewport_size.y);
    void (^layout_block)(void) = ^{
        UIView *host = view.superview;
        if (!host) return;
        CGSize host_size = host.bounds.size;
        CGFloat sx = vp.width > 0.0 ? host_size.width / vp.width : 1.0;
        CGFloat sy = vp.height > 0.0 ? host_size.height / vp.height : 1.0;
        view.frame = CGRectMake(r.origin.x * sx, r.origin.y * sy, r.size.width * sx, r.size.height * sy);
        view.hidden = !visible || r.size.width <= 0.0 || r.size.height <= 0.0;
        if (!view.hidden) [host bringSubviewToFront:view];
    };
    if (NSThread.isMainThread) layout_block(); else dispatch_async(dispatch_get_main_queue(), layout_block);
}

void youtube_ios_load_video(void *handle, const String &video_id) {
    WKWebView *view = gyp_webview(handle);
    if (!view) return;
    NSString *html = gyp_nsstring(gyp_embed_html(video_id));
    dispatch_async(dispatch_get_main_queue(), ^{ [view loadHTMLString:html baseURL:[NSURL URLWithString:@"https://www.youtube.com"]]; });
}
void youtube_ios_eval_javascript(void *handle, const String &script) {
    WKWebView *view = gyp_webview(handle);
    if (!view) return;
    NSString *js = gyp_nsstring(script);
    dispatch_async(dispatch_get_main_queue(), ^{ [view evaluateJavaScript:js completionHandler:nil]; });
}
void youtube_ios_pause(void *handle) { youtube_ios_eval_javascript(handle, "if(window.ytPlayer && ytPlayer.pauseVideo) ytPlayer.pauseVideo();"); }
void youtube_ios_resume(void *handle) {
    WKWebView *view = gyp_webview(handle);
    if (!view) return;
    // Visibility is owned by the Godot Control rectangle. Do not unhide here:
    // the Control may intentionally remain hidden while the app resumes.
    dispatch_async(dispatch_get_main_queue(), ^{ [view setNeedsLayout]; });
}
} // namespace godot
