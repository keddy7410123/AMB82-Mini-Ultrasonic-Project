# AMB82-MINI 中央目標測距

AMB82-MINI 在區域網路上提供網頁。瀏覽器持續載入 640 × 480 的 JPEG 畫面，每張影像都附上一筆本次量到的 HC-SR04 距離。中央框固定在畫面上，作為擺放目標的指引。回波逾時或超出程式接受的 2–400 cm 範圍時，畫面會顯示「無有效距離」。

## 接線

先拔掉 USB 電源，接好原配攝影機排線與 HC-SR04，再接 USB。Echo 有可能輸出 5 V，**必須先分壓再接 AMB82-MINI 的 D4**。

| HC-SR04 | 連接位置 |
|---|---|
| VCC | 5 V 電源。開發板由 USB 供電時，可使用板上 5 V USB 電源腳（V_USB）。 |
| GND | AMB82-MINI 的 GND。使用外部 5 V 時，外部電源也要與板子共地。 |
| TRIG | 板上標示 3（D3 / PF8）。 |
| ECHO | 透過下圖的分壓點接板上標示 4（D4 / PF11）。 |

```text
HC-SR04 ECHO ── 2.2 kΩ ──┬── D4（PF11）
                         │
                       3.3 kΩ
                         │
                        GND
```

Echo 為 5 V 時，分壓點約為 3.0 V。腳位和供電資料可查 [Realtek AMB82-MINI 官方腳位表](https://github.com/Ameba-AIoT/ameba-arduino-doc/blob/main/source/ameba_pro2/amb82-mini/Getting_Started/Getting%20Started%20with%20Ameba.rst) 和 [ElecFreaks HC-SR04 使用手冊](https://elecfreaks.com/download/EF03085-HC-SR04_Ultrasonic_Module_User_Guide.pdf)。

`Config.h` 的腳位設定如下。

```cpp
constexpr int TRIG_PIN = 3;
constexpr int ECHO_PIN = 4;
```

## 上傳與使用

1. 用 Arduino IDE 開啟 `AMB82_Camera_Range.ino`。在 `Config.h` 填入 Wi-Fi 名稱和密碼。
2. 選擇 Realtek AmebaPro2 的 AMB82-MINI 板型和對應的攝影機。原配 V1 通常用 JXF37，V2 通常用 K306P。舊版 SDK 若沒有實際板型或鏡頭的選項，請安裝支援該硬體的 AmebaPro2 版本。保持 Camera FCS Mode 停用。[Realtek 官方 IDE 設定](https://github.com/Ameba-AIoT/ameba-arduino-doc/blob/main/source/ameba_pro2/amb82-mini/Getting_Started/Getting%20Started%20with%20Ameba.rst)
3. 選 USB UART 序列埠，上傳後按 RESET。若使用手動燒錄，先按住 UART_DOWNLOAD，再按下並放開 RESET，最後放開 UART_DOWNLOAD。
4. 開啟 **115200 baud** 序列監控，找到 `Open http://...`。用連到同一個區域網路的電腦或手機開啟該網址。網頁由開發板直接提供。
5. 將 HC-SR04 固定在鏡頭旁，讓兩者朝同一方向。先用平整紙板在感測器前方約 20、50、100 cm 測試，對照尺量結果。再將紙板移開，觀察距離是否改為背景的距離或「無有效距離」。
6. 畫面出現後按「拍照」。瀏覽器會將當下顯示的畫面、中央框及該幀的距離合成一張 640 × 480 JPEG，下載到目前使用的裝置。沒有有效回波時，照片會保留「無有效距離」。影像中斷時會暫時停用拍照。

每次更新依序測距及擷取畫面，因此快速移動的物體可能造成短暫的時間差。單顆 HC-SR04 一次只提供一筆回波距離。如果框外的物體或背景進入超音波感測範圍，讀值可能來自它。示範時先清開周圍，畫面中央一次放一個能反射超音波的物體。框用於引導位置，固定尺寸不會跟著物體改變。

如果連不上網頁，先確認序列監控已印出 IP 且兩台裝置可以在區網互通。如果頁面載入後一直重試，檢查攝影機排線、板型與 Camera Options。取像流程使用 AmebaPro2 的官方 JPEG snapshot API。[Realtek JPEG over HTTP 範例](https://ameba-doc-arduino-sdk.readthedocs-hosted.com/en/latest/ameba_pro2/amb82-mini/Example_Guides/Multimedia/CaptureJPEG/Capture%20JPEG%20display%20over%20HTTP.html)
# AMB82-Mini-Ultrasonic-Project
