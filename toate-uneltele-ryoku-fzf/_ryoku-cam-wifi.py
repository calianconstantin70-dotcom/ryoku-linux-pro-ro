#!/usr/bin/env python3
"""Server HTTPS local zero-ADB pentru streaming cameră Galaxy S24 Ultra cu Auto Blocker ON -> /dev/video10."""
import http.server
import os
import socket
import ssl
import subprocess
import sys
import threading
import time

HTML_PAGE = """<!doctype html>
<html lang="ro"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<title>Ryoku Camera Wi-Fi (Auto Blocker Safe)</title>
<style>
body{margin:0;background:#0e1116;color:#e6edf3;font-family:system-ui,sans-serif;text-align:center;padding:12px}
video{width:100%;max-width:540px;border-radius:12px;background:#000}
.bar{display:flex;gap:8px;justify-content:center;flex-wrap:wrap;margin:10px 0}
button{padding:10px 14px;border:0;border-radius:10px;background:#2563eb;color:#fff;font-weight:600;font-size:15px}
input[type=range]{width:85%;max-width:360px}
</style></head><body>
<h3>📱 Ryoku Camera Wi-Fi (Auto Blocker Safe)</h3>
<video id="v" autoplay playsinline muted></video>
<div class="bar">
  <button onclick="switchCam()">🔄 Schimbă Spate / Față</button>
  <button onclick="toggleRun()" id="btn">⏸️ Pauză</button>
</div>
<div>Zoom: <span id="zv">1.0x</span><br><input id="zr" type="range" min="1" max="8" step="0.1" value="1" oninput="setZoom(this.value)"></div>
<p id="st">Se pornește camera...</p>
<canvas id="c" style="display:none"></canvas>
<script>
let facing='environment', stream=null, running=true, track=null, timer=null;
const v=document.getElementById('v'), c=document.getElementById('c'), ctx=c.getContext('2d'), st=document.getElementById('st');
async function start(){
  if(stream) stream.getTracks().forEach(t=>t.stop());
  stream = await navigator.mediaDevices.getUserMedia({video:{facingMode:facing,width:{ideal:1920},height:{ideal:1080},frameRate:{ideal:30}},audio:false});
  v.srcObject = stream;
  track = stream.getVideoTracks()[0];
  const caps = track.getCapabilities ? track.getCapabilities() : {};
  const zr = document.getElementById('zr');
  if(caps.zoom){ zr.min=caps.zoom.min||1; zr.max=caps.zoom.max||8; zr.step=caps.zoom.step||0.1; zr.value=1; }
  st.textContent = '🟢 Transmitere live către PC activă!';
  if(!timer) loop();
}
async function setZoom(val){
  document.getElementById('zv').textContent = val+'x';
  if(track && track.applyConstraints){ try{ await track.applyConstraints({advanced:[{zoom:parseFloat(val)}]}); }catch(e){} }
}
function switchCam(){ facing = (facing==='environment')?'user':'environment'; start(); }
function toggleRun(){ running=!running; document.getElementById('btn').textContent=running?'⏸️ Pauză':'▶️ Continuă'; }
async function loop(){
  if(running && v.videoWidth>0){
    c.width = v.videoWidth; c.height = v.videoHeight;
    ctx.drawImage(v,0,0);
    c.toBlob(async b=>{
      if(b) try{ await fetch('/frame',{method:'POST',body:b}); }catch(e){}
      timer=setTimeout(loop, 35);
    }, 'image/jpeg', 0.84);
  } else { timer=setTimeout(loop, 100); }
}
start().catch(e=>{ st.textContent='Eroare cameră: '+e; });
</script></body></html>
"""

latest_frame = b""
frame_lock = threading.Lock()
stop_flag = False


class CamHandler(http.server.BaseHTTPRequestHandler):
    def log_message(self, fmt, *args):
        return

    def do_GET(self):
        self.send_response(200)
        self.send_header("Content-Type", "text/html; charset=utf-8")
        self.end_headers()
        self.wfile.write(HTML_PAGE.encode("utf-8"))

    def do_POST(self):
        global latest_frame
        if self.path != "/frame":
            self.send_response(404)
            self.end_headers()
            return
        ln = int(self.headers.get("Content-Length", "0"))
        data = self.rfile.read(ln) if ln > 0 else b""
        if data:
            with frame_lock:
                latest_frame = data
        self.send_response(204)
        self.end_headers()


def get_lan_ip():
    try:
        s = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
        s.connect(("8.8.8.8", 80))
        ip = s.getsockname()[0]
        s.close()
        return ip
    except Exception:
        return "127.0.0.1"


def make_placeholder_jpeg(url_text):
    # Generează 1 cadru JPEG valid 1280x720 ca ffmpeg/mpv să deschidă /dev/video10 instant!
    cmd = [
        "ffmpeg", "-y", "-hide_banner", "-loglevel", "error",
        "-f", "lavfi", "-i", "color=c=#111318:s=1280x720:d=1",
        "-vf", f"drawtext=text='Deschide pe telefon\\: {url_text}':fontcolor=white:fontsize=34:x=(w-text_w)/2:y=(h-text_h)/2",
        "-frames:v", "1", "-f", "image2pipe", "-vcodec", "mjpeg", "pipe:1",
    ]
    try:
        out = subprocess.check_output(cmd, stderr=subprocess.DEVNULL, timeout=4)
        if out:
            return out
    except Exception:
        pass
    cmd2 = [
        "ffmpeg", "-y", "-hide_banner", "-loglevel", "error",
        "-f", "lavfi", "-i", "color=c=#111318:s=1280x720:d=1",
        "-frames:v", "1", "-f", "image2pipe", "-vcodec", "mjpeg", "pipe:1",
    ]
    return subprocess.check_output(cmd2, stderr=subprocess.DEVNULL, timeout=4)


def feeder_loop(ffmpeg_proc):
    while not stop_flag and ffmpeg_proc.poll() is None:
        with frame_lock:
            buf = latest_frame
        if buf:
            try:
                ffmpeg_proc.stdin.write(buf)
                ffmpeg_proc.stdin.flush()
            except Exception:
                break
        time.sleep(0.04)


def main():
    global latest_frame, stop_flag
    v4l_dev = sys.argv[1] if len(sys.argv) > 1 else "/dev/video10"
    port = int(sys.argv[2]) if len(sys.argv) > 2 else 8443
    ip = get_lan_ip()
    url_text = f"https://{ip}:{port}"

    cert_dir = os.path.expanduser("~/.local/state/ryoku-cameraS24Ultra")
    os.makedirs(cert_dir, exist_ok=True)
    cert = os.path.join(cert_dir, "cert.pem")
    key = os.path.join(cert_dir, "key.pem")
    if not (os.path.exists(cert) and os.path.exists(key)):
        subprocess.run([
            "openssl", "req", "-x509", "-newkey", "rsa:2048", "-nodes",
            "-keyout", key, "-out", cert, "-days", "3650", "-subj", "/CN=ryoku-cam"
        ], check=True, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)

    latest_frame = make_placeholder_jpeg(url_text)

    ffmpeg_proc = subprocess.Popen([
        "ffmpeg", "-y", "-hide_banner", "-loglevel", "error",
        "-probesize", "32", "-analyzeduration", "0", "-fflags", "nobuffer",
        "-f", "mjpeg", "-framerate", "25", "-i", "pipe:0",
        "-vf", "scale=1280:720:force_original_aspect_ratio=decrease,pad=1280:720:(ow-iw)/2:(oh-ih)/2,format=yuv420p",
        "-f", "v4l2", v4l_dev
    ], stdin=subprocess.PIPE)

    # Trimite 5 cadre inițiale rapid ca /dev/video10 să devină activ instant
    for _ in range(5):
        ffmpeg_proc.stdin.write(latest_frame)
    ffmpeg_proc.stdin.flush()

    t = threading.Thread(target=feeder_loop, args=(ffmpeg_proc,), daemon=True)
    t.start()

    httpd = http.server.ThreadingHTTPServer(("0.0.0.0", port), CamHandler)
    ctx = ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER)
    ctx.load_cert_chain(certfile=cert, keyfile=key)
    httpd.socket = ctx.wrap_socket(httpd.socket, server_side=True)

    print("🌐 Server Cameră Wi-Fi PORNIT! Deschide pe telefon (Chrome / Samsung Internet):", flush=True)
    print(f"   👉 {url_text}", flush=True)
    print("   (Dacă apare avertisment SSL: Advanced -> Proceed / Continuă -> Permite Camera)", flush=True)
    try:
        httpd.serve_forever()
    except KeyboardInterrupt:
        pass
    finally:
        stop_flag = True
        if ffmpeg_proc:
            ffmpeg_proc.terminate()


if __name__ == "__main__":
    main()
