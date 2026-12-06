package org.godotengine.godotyoutubeplayer;

import android.app.Activity;
import android.os.Build;
import android.os.Process;
import android.util.Log;
import android.view.View;
import android.view.ViewGroup;
import android.webkit.ConsoleMessage;
import android.webkit.SslErrorHandler;
import android.net.http.SslError;
import android.webkit.WebChromeClient;
import android.webkit.WebResourceError;
import android.webkit.WebResourceRequest;
import android.webkit.WebSettings;
import android.webkit.WebView;
import android.webkit.WebViewClient;
import android.widget.FrameLayout;

/**
 * Source-level Android bridge. Compiled directly into the host APK; no AAR.
 * Diagnostic build: WebView navigation, HTTP, SSL and JavaScript-console
 * messages are written to Logcat with the GodotYouTubePlayer tag.
 */
public final class WebViewBridge {
    private static final String TAG = "GodotYouTubePlayer";
    private static final StringBuilder DIAGNOSTICS = new StringBuilder();
    private static final int MAX_DIAGNOSTIC_CHARS = 24000;
    private static boolean dataDirectoryConfigured = false;

    private static void report(int priority, String message) {
        Log.println(priority, TAG, message);
        synchronized (DIAGNOSTICS) {
            DIAGNOSTICS.append(message).append('\n');
            if (DIAGNOSTICS.length() > MAX_DIAGNOSTIC_CHARS) {
                DIAGNOSTICS.delete(0, DIAGNOSTICS.length() - MAX_DIAGNOSTIC_CHARS);
            }
        }
    }

    /** Called by the GDExtension to forward queued Java diagnostics to GDScript. */
    public static String drainDiagnostics() {
        synchronized (DIAGNOSTICS) {
            String result = DIAGNOSTICS.toString();
            DIAGNOSTICS.setLength(0);
            return result;
        }
    }

    private WebViewBridge() {}

    public static WebView create(Activity activity) {
        if (activity == null) throw new IllegalArgumentException("Activity is null");

        if (Build.VERSION.SDK_INT >= 28 && !dataDirectoryConfigured) {
            synchronized (WebViewBridge.class) {
                if (!dataDirectoryConfigured) {
                    WebView.setDataDirectorySuffix("gyp_" + Process.myPid());
                    dataDirectoryConfigured = true;
                }
            }
        }

        report(Log.INFO, "Creating WebView. SDK=" + Build.VERSION.SDK_INT + ", pid=" + Process.myPid());
        WebView view = new WebView(activity);
        WebSettings settings = view.getSettings();
        settings.setJavaScriptEnabled(true);
        settings.setDomStorageEnabled(true);
        // Godot's custom Play button calls the IFrame API through JavaScript.
        // That call is not a native WebView touch event, so requiring a WebView
        // gesture can leave media playback silent or blocked.
        settings.setMediaPlaybackRequiresUserGesture(false);
        settings.setLoadWithOverviewMode(true);
        settings.setUseWideViewPort(true);
        settings.setJavaScriptCanOpenWindowsAutomatically(false);
        settings.setSupportMultipleWindows(false);
        view.setBackgroundColor(0xFF000000);
        // Keep WebView composited as a hardware-accelerated view above Godot's
        // render view. This is particularly important for embedded video.
        view.setLayerType(View.LAYER_TYPE_HARDWARE, null);
        view.setFocusable(true);
        view.setFocusableInTouchMode(true);

        view.setWebViewClient(new WebViewClient() {
            @Override
            public void onPageStarted(WebView webView, String url, android.graphics.Bitmap favicon) {
                report(Log.INFO, "Page started: " + url);
            }

            @Override
            public void onPageFinished(WebView webView, String url) {
                report(Log.INFO, "Page finished: " + url);
            }

            @Override
            public void onReceivedError(WebView webView, WebResourceRequest request, WebResourceError error) {
                if (request != null && request.isForMainFrame()) {
                    report(Log.ERROR, "Main-frame load error: " + request.getUrl() + " code=" + error.getErrorCode()
                            + " description=" + error.getDescription());
                } else if (request != null) {
                    report(Log.WARN, "Resource load error: " + request.getUrl() + " code=" + error.getErrorCode()
                            + " description=" + error.getDescription());
                }
            }

            @Override
            public void onReceivedHttpError(WebView webView, WebResourceRequest request,
                                            android.webkit.WebResourceResponse response) {
                report(Log.ERROR, "HTTP " + response.getStatusCode() + " for " + request.getUrl());
            }

            @Override
            public void onReceivedSslError(WebView webView, SslErrorHandler handler, SslError error) {
                report(Log.ERROR, "SSL error: " + error);
                // Never bypass certificate validation.
                handler.cancel();
            }
        });

        view.setWebChromeClient(new WebChromeClient() {
            @Override
            public boolean onConsoleMessage(ConsoleMessage message) {
                String line = "JS " + message.messageLevel() + ": " + message.message()
                        + " (" + message.sourceId() + ":" + message.lineNumber() + ")";
                if (message.messageLevel() == ConsoleMessage.MessageLevel.ERROR) report(Log.ERROR, line);
                else report(Log.INFO, line);
                return true;
            }
        });

        View decor = activity.getWindow().getDecorView();
        if (!(decor instanceof ViewGroup)) {
            view.destroy();
            throw new IllegalStateException("Window decor is not a ViewGroup");
        }
        FrameLayout.LayoutParams params = new FrameLayout.LayoutParams(1, 1);
        ((ViewGroup) decor).addView(view, params);
        view.setVisibility(View.VISIBLE);
        view.bringToFront();
        if (Build.VERSION.SDK_INT >= 21) view.setElevation(10000.0f);
        report(Log.INFO, "WebView attached to activity decor view; hardwareAccelerated="
                + view.isHardwareAccelerated() + ", decor=" + decor.getWidth() + "x" + decor.getHeight());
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
        if (visible) view.bringToFront();
        report(Log.DEBUG, "WebView rect x=" + x + " y=" + y + " w=" + width + " h=" + height
                + " visible=" + visible + " actual=" + view.getWidth() + "x" + view.getHeight()
                + " hardwareAccelerated=" + view.isHardwareAccelerated());
    }

    public static void remove(Activity activity, WebView view) {
        if (view == null) return;
        report(Log.INFO, "Removing WebView");
        ViewParentRemoval.removeFromParent(view);
        view.stopLoading();
        view.loadUrl("about:blank");
        view.removeAllViews();
        view.destroy();
    }

    public static void loadHtml(WebView view, String html) {
        if (view == null) return;
        String appOrigin = "https://" + view.getContext().getPackageName();
        String appBaseUrl = appOrigin + "/";
        String preparedHtml = html == null ? "" : html.replace("__GYP_APP_ORIGIN__", appOrigin);
        report(Log.INFO, "Loading HTML into WebView; chars=" + preparedHtml.length()
                + ", appOrigin=" + appOrigin);
        // YouTube requires embedded-player requests to identify the host app.
        // loadDataWithBaseURL supplies the HTTP Referer for the local HTML page.
        view.loadDataWithBaseURL(appBaseUrl, preparedHtml,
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
