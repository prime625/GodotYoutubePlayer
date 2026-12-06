package org.godotengine.godotyoutubeplayer;

import android.app.Activity;
import android.os.Build;
import android.os.Process;
import android.view.View;
import android.view.ViewGroup;
import android.webkit.WebSettings;
import android.webkit.WebView;
import android.widget.FrameLayout;

/**
 * Small source-level Android bridge for GodotYouTubePlayer.
 * This Java file is compiled directly into the host APK's source set; it is NOT
 * packaged as an Android library/AAR.
 */
public final class WebViewBridge {
    private static boolean dataDirectoryConfigured = false;

    private WebViewBridge() {}

    public static WebView create(Activity activity) {
        if (activity == null) throw new IllegalArgumentException("Activity is null");

        // Must run before the first WebView is instantiated in this process.
        if (Build.VERSION.SDK_INT >= 28 && !dataDirectoryConfigured) {
            synchronized (WebViewBridge.class) {
                if (!dataDirectoryConfigured) {
                    WebView.setDataDirectorySuffix("gyp_" + Process.myPid());
                    dataDirectoryConfigured = true;
                }
            }
        }

        WebView view = new WebView(activity);
        WebSettings settings = view.getSettings();
        settings.setJavaScriptEnabled(true);
        settings.setDomStorageEnabled(true);
        settings.setMediaPlaybackRequiresUserGesture(true);
        settings.setLoadWithOverviewMode(true);
        settings.setUseWideViewPort(true);
        view.setBackgroundColor(0xFF000000);
        view.setFocusable(true);
        view.setFocusableInTouchMode(true);

        View decor = activity.getWindow().getDecorView();
        if (!(decor instanceof ViewGroup)) {
            view.destroy();
            throw new IllegalStateException("Window decor is not a ViewGroup");
        }
        FrameLayout.LayoutParams params = new FrameLayout.LayoutParams(1, 1);
        ((ViewGroup) decor).addView(view, params);
        view.setVisibility(View.VISIBLE);
        return view;
    }

    public static void setRect(Activity activity, WebView view,
                               int x, int y, int width, int height, boolean visible) {
        if (activity == null || view == null) return;
        FrameLayout.LayoutParams params = new FrameLayout.LayoutParams(
                Math.max(1, width), Math.max(1, height));
        view.setLayoutParams(params);
        view.setX(x);
        view.setY(y);
        view.setVisibility(visible ? View.VISIBLE : View.GONE);
    }

    public static void remove(Activity activity, WebView view) {
        if (view == null) return;
        ViewParentRemoval.removeFromParent(view);
        view.stopLoading();
        view.loadUrl("about:blank");
        view.removeAllViews();
        view.destroy();
    }

    public static void loadHtml(WebView view, String html) {
        if (view == null) return;
        view.loadDataWithBaseURL("https://www.youtube.com", html,
                "text/html", "UTF-8", null);
    }

    public static void evaluate(WebView view, String script) {
        if (view == null) return;
        view.evaluateJavascript(script, null);
    }

    private static final class ViewParentRemoval {
        static void removeFromParent(View view) {
            if (view.getParent() instanceof ViewGroup) {
                ((ViewGroup) view.getParent()).removeView(view);
            }
        }
    }
}