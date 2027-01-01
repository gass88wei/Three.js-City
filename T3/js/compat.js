/**
 * 现代 WebKit 兼容补丁：
 * 这个项目写于 2013 年，体感驾驶（headtrackr / MotionDetection）使用的是已废弃的
 * navigator.getUserMedia 回调接口、URL.createObjectURL(MediaStream) 和 stream.stop()。
 * 在现代 WebKitGTK 中这些接口已被移除，这里做一层薄薄的垫片，
 * 让老代码无需改写也能继续工作。
 */
(function () {
    'use strict';

    // 1) navigator.getUserMedia 回调式 API -> mediaDevices.getUserMedia
    if (!navigator.getUserMedia && navigator.mediaDevices &&
        navigator.mediaDevices.getUserMedia) {
        navigator.getUserMedia = function (constraints, success, error) {
            navigator.mediaDevices.getUserMedia(constraints).then(function (stream) {
                if (success) { success(stream); }
            }, function (err) {
                if (error) { error(err); }
            });
        };
    }

    // 2) MediaStream.prototype.stop（旧 API）-> 逐个停止 track
    if (window.MediaStream && !MediaStream.prototype.stop) {
        MediaStream.prototype.stop = function () {
            this.getTracks().forEach(function (track) { track.stop(); });
        };
    }

    // 3) URL.createObjectURL(MediaStream) + video.src = blobURL
    //    现代规范要求用 video.srcObject = stream。这里用一张映射表把旧写法
    //    翻译成 srcObject，不影响普通的 Blob URL。
    var streamMap = {};
    var streamSeq = 0;
    var nativeCreateObjectURL = window.URL && window.URL.createObjectURL;

    if (nativeCreateObjectURL && window.HTMLMediaElement) {
        window.URL.createObjectURL = function (obj) {
            if (window.MediaStream && obj instanceof MediaStream) {
                streamSeq += 1;
                var key = 'mediastream:compat-' + streamSeq;
                streamMap[key] = obj;
                return key;
            }
            return nativeCreateObjectURL.call(window.URL, obj);
        };

        var srcDescriptor = Object.getOwnPropertyDescriptor(
            HTMLMediaElement.prototype, 'src');
        if (srcDescriptor && srcDescriptor.set) {
            Object.defineProperty(HTMLMediaElement.prototype, 'src', {
                configurable: true,
                enumerable: srcDescriptor.enumerable,
                get: srcDescriptor.get,
                set: function (value) {
                    if (typeof value === 'string' && streamMap.hasOwnProperty(value)) {
                        if ('srcObject' in this) {
                            this.srcObject = streamMap[value];
                            return;
                        }
                    }
                    return srcDescriptor.set.call(this, value);
                }
            });
        }
    }
})();
