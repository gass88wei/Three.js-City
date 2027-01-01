package main

import (
	"context"
	"embed"
	"flag"
	"fmt"
	"log"
	"net"
	"net/http"
	"os"
	"os/signal"
	"runtime"
	"syscall"
	"time"
)

// 把整个游戏（T3 + 公共库）打进二进制，运行时不需要任何外部文件。
//
//go:embed T3 boilerplate_lib
var embeddedAssets embed.FS

// version 在构建时通过 -ldflags "-X main.version=..." 注入。
var version = "dev"

const (
	appName     = "three-city"
	defaultPort = 17888
	pagePath    = "/T3/"
	windowTitle = "城市驾驶 · Three.js City"
	defaultW    = 1280
	defaultH    = 800
)

func main() {
	// GTK 必须在主线程初始化并运行事件循环。
	runtime.LockOSThread()

	showVersion := flag.Bool("version", false, "打印版本号并退出")
	port := flag.Int("port", defaultPort, "本地资源服务端口，0 表示随机端口")
	serveOnly := flag.Bool("serve-only", false, "只启动本地资源服务，不打开窗口（自动化验证用）")
	devtools := flag.Bool("devtools", false, "启用 WebKit 开发者工具")
	flag.Parse()

	if *showVersion {
		fmt.Printf("%s %s\n", appName, version)
		return
	}

	handler, err := newAssetHandler()
	if err != nil {
		log.Fatalf("[%s] 加载内嵌资源失败: %v", appName, err)
	}

	ln, err := listenLocal(*port)
	if err != nil {
		log.Fatalf("[%s] 无法监听本地端口: %v", appName, err)
	}
	actualPort := ln.Addr().(*net.TCPAddr).Port
	pageURL := fmt.Sprintf("http://127.0.0.1:%d%s", actualPort, pagePath)

	srv := &http.Server{
		Handler:           handler,
		ReadHeaderTimeout: 10 * time.Second,
	}
	go func() {
		if err := srv.Serve(ln); err != nil && err != http.ErrServerClosed {
			log.Printf("[%s] 本地资源服务退出: %v", appName, err)
		}
	}()
	log.Printf("[%s] 资源服务: %s", appName, pageURL)

	if *serveOnly {
		fmt.Printf("SERVING %s\n", pageURL)
		waitForSignal()
		shutdownServer(srv)
		return
	}

	if err := runWebKit(pageURL, windowTitle, defaultW, defaultH, *devtools); err != nil {
		shutdownServer(srv)
		fmt.Fprintf(os.Stderr, "[%s] 启动窗口失败: %v\n", appName, err)
		os.Exit(1)
	}
	shutdownServer(srv)
}

func newAssetHandler() (http.Handler, error) {
	fileServer := http.FileServerFS(embeddedAssets)

	mux := http.NewServeMux()
	mux.HandleFunc("/__health", func(w http.ResponseWriter, r *http.Request) {
		w.Header().Set("Content-Type", "application/json; charset=utf-8")
		_, _ = w.Write([]byte(`{"status":"ok","app":"three-city"}`))
	})
	mux.HandleFunc("/", func(w http.ResponseWriter, r *http.Request) {
		switch r.URL.Path {
		case "/":
			http.Redirect(w, r, pagePath, http.StatusFound)
			return
		case "/T3", "/T3/index.html", "/index.html":
			http.Redirect(w, r, pagePath, http.StatusMovedPermanently)
			return
		}
		fileServer.ServeHTTP(w, r)
	})
	return mux, nil
}

// listenLocal 优先使用固定端口（localStorage 按 origin 隔离，端口固定才能保存镜头），
// 端口被占用时退回随机端口。
func listenLocal(port int) (net.Listener, error) {
	if port > 0 {
		ln, err := net.Listen("tcp", fmt.Sprintf("127.0.0.1:%d", port))
		if err == nil {
			return ln, nil
		}
		log.Printf("[%s] 端口 %d 不可用（%v），改用随机端口", appName, port, err)
	}
	return net.Listen("tcp", "127.0.0.1:0")
}

func waitForSignal() {
	ch := make(chan os.Signal, 1)
	signal.Notify(ch, syscall.SIGINT, syscall.SIGTERM)
	<-ch
}

func shutdownServer(srv *http.Server) {
	ctx, cancel := context.WithTimeout(context.Background(), 2*time.Second)
	defer cancel()
	_ = srv.Shutdown(ctx)
}
