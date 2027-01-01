#include "webkit.h"
#include <gdk/gdkkeysyms.h>
#include <jsc/jsc.h>
#include <stdio.h>

#define LOG_PREFIX "[three-city] "

/* 注入到页面最前面：把页面里的 JS 报错/警告转发到原生 stderr，方便排错 */
static const gchar *JS_ERROR_REPORTER =
    "(function(){"
    "  function send(level, msg) {"
    "    try {"
    "      if (window.webkit && window.webkit.messageHandlers && window.webkit.messageHandlers.threecityLog) {"
    "        window.webkit.messageHandlers.threecityLog.postMessage(level + ': ' + msg);"
    "      }"
    "    } catch (e) {}"
    "  }"
    "  try {"
    "    var origError = console.error;"
    "    console.error = function () {"
    "      send('console.error', Array.prototype.map.call(arguments, function (a) {"
    "        return (a && a.stack) ? a.stack : String(a);"
    "      }).join(' '));"
    "      return origError.apply(console, arguments);"
    "    };"
    "    window.addEventListener('error', function (e) {"
    "      var msg = (e.message || 'unknown');"
    "      if (e.error && e.error.stack) { msg += ' | stack: ' + e.error.stack; }"
    "      send('pageerror', msg + ' @ ' + (e.filename || '?') + ':' + (e.lineno || 0));"
    "    });"
    "    window.addEventListener('unhandledrejection', function (e) {"
    "      send('unhandledrejection', String(e.reason));"
    "    });"
    "    var readySent = false;"
    "    function checkReady() {"
    "      if (readySent) { return; }"
    "      try {"
    "        if (window.T3 && T3.Application && T3.Application.world && T3.Application.world.car && T3.Application.world.renderer) {"
    "          readySent = true;"
    "          send('app', '游戏世界已初始化完成（world + car + renderer）');"
    "          return;"
    "        }"
    "      } catch (e) {}"
    "      setTimeout(checkReady, 1000);"
    "    }"
    "    window.addEventListener('load', function () { setTimeout(checkReady, 500); });"
    "  } catch (e) {}"
    "})();";

static void on_script_message(WebKitUserContentManager *manager,
                              WebKitJavascriptResult *result,
                              gpointer user_data) {
    (void)manager;
    (void)user_data;
    if (result == NULL) {
        return;
    }
    JSCValue *value = webkit_javascript_result_get_js_value(result);
    if (value != NULL && jsc_value_is_string(value)) {
        gchar *text = jsc_value_to_string(value);
        fprintf(stderr, LOG_PREFIX "[js] %s\n", text);
        g_free(text);
    }
}

static void on_title_changed(GObject *object, GParamSpec *pspec, gpointer user_data) {
    (void)pspec;
    GtkWindow *window = GTK_WINDOW(user_data);
    const gchar *title = webkit_web_view_get_title(WEBKIT_WEB_VIEW(object));
    if (title != NULL && title[0] != '\0') {
        gtk_window_set_title(window, title);
    }
}

/* 本应用是本地游戏：只放行摄像头/麦克风请求（体感驾驶需要），其余权限一律拒绝 */
static gboolean on_permission_request(WebKitWebView *web_view,
                                      WebKitPermissionRequest *request,
                                      gpointer user_data) {
    (void)web_view;
    (void)user_data;
    if (WEBKIT_IS_USER_MEDIA_PERMISSION_REQUEST(request)) {
        fprintf(stderr, LOG_PREFIX "已允许摄像头/麦克风访问\n");
        webkit_permission_request_allow(request);
    } else {
        webkit_permission_request_deny(request);
    }
    return TRUE;
}

static gboolean is_window_fullscreen(GtkWindow *window) {
    GdkWindow *gw = gtk_widget_get_window(GTK_WIDGET(window));
    return gw != NULL && (gdk_window_get_state(gw) & GDK_WINDOW_STATE_FULLSCREEN) != 0;
}

/* F11 切换全屏；Esc 退出全屏；其余按键交给网页（WASD 开车） */
static gboolean on_key_press(GtkWidget *widget, GdkEventKey *event, gpointer user_data) {
    (void)user_data;
    GtkWindow *window = GTK_WINDOW(widget);
    if (event->keyval == GDK_KEY_F11) {
        if (is_window_fullscreen(window)) {
            gtk_window_unfullscreen(window);
        } else {
            gtk_window_fullscreen(window);
        }
        return TRUE;
    }
    if (event->keyval == GDK_KEY_Escape && is_window_fullscreen(window)) {
        gtk_window_unfullscreen(window);
        return TRUE;
    }
    return FALSE;
}

/* 网页调用 HTML5 全屏（游戏里按 f 键）时，同步到原生窗口 */
static gboolean on_enter_fullscreen(WebKitWebView *web_view, gpointer user_data) {
    (void)web_view;
    gtk_window_fullscreen(GTK_WINDOW(user_data));
    return TRUE;
}

static gboolean on_leave_fullscreen(WebKitWebView *web_view, gpointer user_data) {
    (void)web_view;
    gtk_window_unfullscreen(GTK_WINDOW(user_data));
    return TRUE;
}

/* 只允许停留在本地页面，外部链接一律拦截，避免把窗口导航走 */
static gboolean on_decide_policy(WebKitWebView *web_view,
                                 WebKitPolicyDecision *decision,
                                 WebKitPolicyDecisionType type,
                                 gpointer user_data) {
    (void)web_view;
    (void)user_data;
    if (type != WEBKIT_POLICY_DECISION_TYPE_NAVIGATION_ACTION) {
        return FALSE;
    }
    WebKitNavigationAction *action =
        webkit_navigation_policy_decision_get_navigation_action(
            WEBKIT_NAVIGATION_POLICY_DECISION(decision));
    WebKitURIRequest *request = webkit_navigation_action_get_request(action);
    const gchar *uri = webkit_uri_request_get_uri(request);
    if (uri != NULL && (g_str_has_prefix(uri, "http://127.0.0.1:") ||
                        g_str_has_prefix(uri, "about:"))) {
        return FALSE;
    }
    fprintf(stderr, LOG_PREFIX "已拦截外部跳转: %s\n", uri != NULL ? uri : "(null)");
    webkit_policy_decision_ignore(decision);
    return TRUE;
}

static gboolean on_load_failed(WebKitWebView *web_view,
                               WebKitLoadEvent load_event,
                               const gchar *failing_uri,
                               GError *error,
                               gpointer user_data) {
    (void)web_view;
    (void)load_event;
    (void)user_data;
    fprintf(stderr, LOG_PREFIX "页面加载失败: %s (%s)\n",
            failing_uri != NULL ? failing_uri : "?",
            error != NULL ? error->message : "unknown");
    return FALSE;
}

static void on_load_changed(WebKitWebView *web_view,
                            WebKitLoadEvent load_event,
                            gpointer user_data) {
    (void)web_view;
    (void)user_data;
    static const char *names[] = {"STARTED", "REDIRECTED", "COMMITTED", "FINISHED"};
    int idx = (int)load_event;
    if (idx >= 0 && idx <= 3) {
        fprintf(stderr, LOG_PREFIX "load-changed: %s\n", names[idx]);
    }
}

static gboolean reload_timeout(gpointer data) {
    WebKitWebView *web_view = WEBKIT_WEB_VIEW(data);
    fprintf(stderr, LOG_PREFIX "正在重新加载页面\n");
    webkit_web_view_reload(web_view);
    g_object_unref(web_view);
    return G_SOURCE_REMOVE;
}

/* 渲染进程崩溃时自动重载，而不是留下一个白窗口 */
static void on_web_process_terminated(WebKitWebView *web_view,
                                      WebKitWebProcessTerminationReason reason,
                                      gpointer user_data) {
    (void)user_data;
    fprintf(stderr, LOG_PREFIX "渲染进程异常退出 (reason=%d)，2 秒后自动恢复\n", (int)reason);
    g_timeout_add_seconds(2, reload_timeout, g_object_ref(web_view));
}

static void on_window_destroy(GtkWidget *widget, gpointer user_data) {
    (void)widget;
    (void)user_data;
    gtk_main_quit();
}

int launch_window(const char *url, const char *title, int width, int height, gboolean devtools) {
    int argc = 0;
    char **argv = NULL;
    if (!gtk_init_check(&argc, &argv)) {
        fprintf(stderr, LOG_PREFIX "gtk_init_check 失败：没有可用的图形显示\n");
        return 1;
    }

    /* 固定程序名，让 localStorage 等站点数据落在稳定目录里 */
    g_set_prgname("three-city");
    g_set_application_name("城市驾驶");

    GtkWidget *window = gtk_window_new(GTK_WINDOW_TOPLEVEL);
    gtk_window_set_title(GTK_WINDOW(window), title);
    gtk_window_set_default_size(GTK_WINDOW(window), width, height);
    gtk_window_set_position(GTK_WINDOW(window), GTK_WIN_POS_CENTER);
    g_signal_connect(window, "destroy", G_CALLBACK(on_window_destroy), NULL);

    /* 用户脚本管理器：注册日志通道并注入 JS 错误转发脚本，必须在创建 WebView 之前挂好 */
    WebKitUserContentManager *content_manager = webkit_user_content_manager_new();
    g_signal_connect(content_manager, "script-message-received::threecityLog",
                     G_CALLBACK(on_script_message), NULL);
    webkit_user_content_manager_register_script_message_handler(content_manager, "threecityLog");
    WebKitUserScript *reporter = webkit_user_script_new(
        JS_ERROR_REPORTER,
        WEBKIT_USER_CONTENT_INJECT_TOP_FRAME,
        WEBKIT_USER_SCRIPT_INJECT_AT_DOCUMENT_START,
        NULL, NULL);
    webkit_user_content_manager_add_script(content_manager, reporter);
    webkit_user_script_unref(reporter);

    WebKitWebView *web_view =
        WEBKIT_WEB_VIEW(webkit_web_view_new_with_user_content_manager(content_manager));
    g_object_unref(content_manager);
    WebKitSettings *settings = webkit_web_view_get_settings(web_view);
    webkit_settings_set_enable_webgl(settings, TRUE);
    webkit_settings_set_enable_webaudio(settings, TRUE);
    /* 本地游戏不需要用户先点一下才出声 */
    webkit_settings_set_media_playback_requires_user_gesture(settings, FALSE);
    webkit_settings_set_enable_media_stream(settings, TRUE);
    webkit_settings_set_enable_developer_extras(settings, devtools);
    webkit_settings_set_javascript_can_open_windows_automatically(settings, FALSE);

    gtk_container_add(GTK_CONTAINER(window), GTK_WIDGET(web_view));

    g_signal_connect(web_view, "permission-request", G_CALLBACK(on_permission_request), NULL);
    g_signal_connect(web_view, "enter-fullscreen", G_CALLBACK(on_enter_fullscreen), window);
    g_signal_connect(web_view, "leave-fullscreen", G_CALLBACK(on_leave_fullscreen), window);
    g_signal_connect(web_view, "notify::title", G_CALLBACK(on_title_changed), window);
    g_signal_connect(web_view, "decide-policy", G_CALLBACK(on_decide_policy), NULL);
    g_signal_connect(web_view, "load-failed", G_CALLBACK(on_load_failed), NULL);
    g_signal_connect(web_view, "load-changed", G_CALLBACK(on_load_changed), NULL);
    g_signal_connect(web_view, "web-process-terminated", G_CALLBACK(on_web_process_terminated), NULL);
    g_signal_connect(window, "key-press-event", G_CALLBACK(on_key_press), NULL);

    webkit_web_view_load_uri(web_view, url);
    gtk_widget_show_all(window);
    gtk_widget_grab_focus(GTK_WIDGET(web_view));
    gtk_main();
    return 0;
}
