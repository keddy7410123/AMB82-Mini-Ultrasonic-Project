#pragma once

static const char WEB_PAGE[] = R"HTML(<!doctype html>
<html lang="zh-Hant">
<head>
  <meta charset="utf-8">
  <meta name="viewport" content="width=device-width, initial-scale=1">
  <meta name="color-scheme" content="dark">
  <link rel="icon" href="data:,">
  <title>AMB82 中央測距</title>
  <style>
    * { box-sizing: border-box; }
    body {
      margin: 0;
      background: #10191b;
      color: #eef6f5;
      font-family: system-ui, sans-serif;
    }
    main { max-width: 800px; margin: auto; padding: clamp(16px, 4vw, 36px); }
    header { display: flex; align-items: baseline; justify-content: space-between; gap: 12px; }
    h1 { font-size: clamp(20px, 4vw, 28px); margin: 0 0 14px; }
    #state { color: #a8c0bf; font-size: 14px; }
    .preview {
      position: relative;
      overflow: hidden;
      border: 1px solid #3c5253;
      border-radius: 12px;
      background: #091010;
    }
    canvas { display: block; width: 100%; height: auto; }
    .target {
      position: absolute;
      inset: 34% 35%;
      border: 2px solid #c5d4d3;
      box-shadow: 0 0 0 1px #091010;
      border-radius: 4px;
    }
    .preview[data-valid="true"] .target { border-color: #78f0b5; }
    #distance {
      position: absolute;
      top: calc(100% + 8px);
      left: 50%;
      transform: translateX(-50%);
      border-radius: 5px;
      padding: 6px 10px;
      background: #091010;
      color: #eef6f5;
      font-size: clamp(14px, 3.5vw, 20px);
      font-variant-numeric: tabular-nums;
      white-space: nowrap;
    }
    .actions {
      display: flex;
      align-items: center;
      gap: 12px;
      margin-top: 14px;
    }
    #capture {
      padding: 10px 18px;
      border: 0;
      border-radius: 8px;
      background: #78f0b5;
      color: #10251b;
      font: inherit;
      font-weight: 650;
      cursor: pointer;
    }
    #capture:disabled { opacity: .45; cursor: default; }
    #capture:focus-visible { outline: 2px solid #eef6f5; outline-offset: 3px; }
    #capture-status { color: #b3c7c6; font-size: 14px; }
    .hint { color: #b3c7c6; line-height: 1.6; }
  </style>
</head>
<body>
  <main>
    <header>
      <h1>AMB82 中央測距</h1>
      <span id="state" role="status">連線中</span>
    </header>
    <div class="preview" id="preview">
      <canvas id="camera" width="640" height="480" aria-label="即時攝影機畫面"></canvas>
      <div class="target" id="target"><output id="distance" aria-live="off">—</output></div>
    </div>
    <div class="actions">
      <button id="capture" type="button" disabled>拍照</button>
      <span id="capture-status" role="status"></span>
    </div>
    <p class="hint">一次將一個物體放在中央框內，並讓背景離感測器遠一些。</p>
  </main>
  <script>
    const canvas = document.getElementById('camera');
    const context = canvas.getContext('2d');
    const preview = document.getElementById('preview');
    const target = document.getElementById('target');
    const distance = document.getElementById('distance');
    const state = document.getElementById('state');
    const capture = document.getElementById('capture');
    const captureStatus = document.getElementById('capture-status');

    capture.addEventListener('click', () => {
      if (capture.disabled) return;

      try {
        const photo = document.createElement('canvas');
        photo.width = canvas.width;
        photo.height = canvas.height;
        const brush = photo.getContext('2d');
        brush.drawImage(canvas, 0, 0);

        // Map the on-screen target to the original camera resolution.
        const frame = canvas.getBoundingClientRect();
        const box = target.getBoundingClientRect();
        const scaleX = photo.width / frame.width;
        const scaleY = photo.height / frame.height;
        const x = (box.left - frame.left) * scaleX;
        const y = (box.top - frame.top) * scaleY;
        const width = box.width * scaleX;
        const height = box.height * scaleY;
        brush.lineWidth = 5;
        brush.strokeStyle = '#091010';
        brush.strokeRect(x, y, width, height);
        brush.lineWidth = 3;
        brush.strokeStyle = preview.dataset.valid === 'true' ? '#78f0b5' : '#c5d4d3';
        brush.strokeRect(x, y, width, height);

        const label = distance.textContent;
        const labelTop = y + height + 8;
        brush.font = '20px system-ui, sans-serif';
        brush.textAlign = 'center';
        brush.textBaseline = 'middle';
        const labelWidth = brush.measureText(label).width + 20;
        brush.fillStyle = '#091010';
        brush.fillRect((photo.width - labelWidth) / 2, labelTop, labelWidth, 32);
        brush.fillStyle = '#eef6f5';
        brush.fillText(label, photo.width / 2, labelTop + 16);

        const link = document.createElement('a');
        const timestamp = new Date().toISOString().replace(/[:.]/g, '-');
        link.href = photo.toDataURL('image/jpeg', 0.92);
        if (!link.href.startsWith('data:image/jpeg;')) throw new Error('JPEG encoding failed');
        link.download = 'AMB82-' + timestamp + '.jpg';
        document.body.append(link);
        link.click();
        link.remove();
        captureStatus.textContent = '已送出照片下載';
      } catch {
        captureStatus.textContent = '照片無法儲存，請重試';
      }
    });

    async function refresh() {
      const started = performance.now();
      const abort = new AbortController();
      const timeout = setTimeout(() => abort.abort(), 3000);
      let nextDelay = 800;

      try {
        const response = await fetch('/frame.jpg', { cache: 'no-store', signal: abort.signal });
        if (!response.ok) throw new Error('Frame unavailable');

        const mm = Number(response.headers.get('X-Distance-Mm'));
        const url = URL.createObjectURL(await response.blob());
        try {
          const image = new Image();
          image.src = url;
          await image.decode();
          context.drawImage(image, 0, 0, canvas.width, canvas.height);
        } finally {
          URL.revokeObjectURL(url);
        }

        const valid = Number.isInteger(mm) && mm >= 20 && mm <= 4000;
        preview.dataset.valid = String(valid);
        distance.textContent = valid ? (mm / 10).toFixed(1) + ' cm' : '無有效距離';
        state.textContent = '即時畫面';
        capture.disabled = false;
        nextDelay = Math.max(20, 180 - (performance.now() - started));
      } catch {
        context.clearRect(0, 0, canvas.width, canvas.height);
        preview.dataset.valid = 'false';
        distance.textContent = '—';
        state.textContent = '影像中斷，重試中';
        capture.disabled = true;
      } finally {
        clearTimeout(timeout);
        setTimeout(refresh, nextDelay);
      }
    }

    refresh();
  </script>
</body>
</html>
)HTML";
