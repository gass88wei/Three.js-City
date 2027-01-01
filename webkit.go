package main

/*
#cgo pkg-config: webkit2gtk-4.1 gtk+-3.0
#include <stdlib.h>
#include "webkit.h"
*/
import "C"

import (
	"errors"
	"unsafe"
)

// runWebKit 打开原生窗口并阻塞在 GTK 主循环里，窗口关闭后返回。
func runWebKit(pageURL, title string, width, height int, devtools bool) error {
	cURL := C.CString(pageURL)
	defer C.free(unsafe.Pointer(cURL))
	cTitle := C.CString(title)
	defer C.free(unsafe.Pointer(cTitle))

	var dev C.gboolean
	if devtools {
		dev = 1
	}

	if C.launch_window(cURL, cTitle, C.int(width), C.int(height), dev) != 0 {
		return errors.New("GTK 初始化失败：没有可用的图形显示（请检查 DISPLAY / WAYLAND_DISPLAY，或在桌面会话中运行）")
	}
	return nil
}
