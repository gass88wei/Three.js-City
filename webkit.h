#ifndef THREE_CITY_WEBKIT_H
#define THREE_CITY_WEBKIT_H

#include <gtk/gtk.h>
#include <webkit2/webkit2.h>

/*
 * 创建 GTK 窗口 + WebKitWebView 并进入主循环。
 * 返回 0 表示正常退出，非 0 表示 GTK 初始化失败（例如没有可用显示）。
 */
int launch_window(const char *url, const char *title, int width, int height, gboolean devtools);

#endif /* THREE_CITY_WEBKIT_H */
