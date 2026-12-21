# EnvBridge-IoT

Hệ thống thu thập, truyền tải và hiển thị dữ liệu môi trường (Nhiệt độ & Độ ẩm) theo kiến trúc **Edge IoT Gateway**, kết hợp truyền thông không dây tầm ngắn (**BLE Advertising**), giao thức đóng khung nối tiếp tin cậy (**UART / MIN Protocol**) hiển thị cục bộ trên **STM32 + TFT LCD**, và đồng bộ lên máy chủ qua **Wi-Fi / MQTTS (Mutual TLS)**.

---

## 1. Kiến trúc hệ thống

```mermaid
flowchart LR
    subgraph Node1["1. Sensor Node (ESP32-S3)"]
        DHT11["Cảm biến DHT11<br/>(GPIO4)"] -->|1-Wire| Beacon["sensor_ble_beacon<br/>(BLE Broadcaster)"]
    end

    subgraph Node2["2. Edge Gateway (ESP32-S3)"]
        Gateway["edge_ble_mqtt_gateway<br/>(BLE Observer + Wi-Fi STA)"]
    end

    subgraph Node3["3. Display Node (STM32F103C8T6)"]
        STM32["receive_data<br/>(USART1 + Ring Buffer + MIN)"] -->|SPI1| TFT["Màn hình TFT ST7735<br/>(128x160 RGB565)"]
    end

    subgraph Cloud["4. IoT Broker (Raspberry Pi 4 / Server)"]
        Broker["Mosquitto Broker<br/>(Port 8884 - mTLS)"]
    end

    Beacon -.->|"BLE Legacy Advertising<br/>(UUID 0x181A, Non-Connectable)"| Gateway
    Gateway -->|"UART1 (115200 8N1)<br/>MIN Protocol (ID 0x01)"| STM32
    Gateway ==>|"Wi-Fi + MQTTS (mTLS)<br/>JSON Payload"| Broker
```

---

## 2. Phiên bản công cụ & Môi trường phát triển

| Thành phần | Phiên bản sử dụng | Ghi chú |
| :--- | :--- | :--- |
| **ESP-IDF** | **v5.3.6** | Dùng cho cả `sensor_ble_beacon` và `edge_ble_mqtt_gateway` |
| **Bluetooth Stack (ESP)** | **Bluedroid** (BLE 4.2/5.0 Legacy Adv) | Giải phóng bộ nhớ Classic BT (`ESP_BT_MODE_BLE`) |
| **STM32CubeIDE / Toolchain** | **GNU Tools for STM32 (12.3.rel1)** | Biên dịch firmware cho `STM32F103C8Tx` |
| **STM32CubeMX / HAL** | **CubeMX v6.13.0** / **STM32Cube FW_F1 V1.8.7** | File cấu hình ngoại vi `receive_data.ioc` |
| **MQTT Broker** | **Eclipse Mosquitto** | Cấu hình TLS hai chiều (Mutual Authentication) trên cổng `8884` |

---

## 3. Danh sách thiết bị & Sơ đồ kết nối phần cứng

### 3.1. Danh sách thiết bị
1. **02 × Mạch ESP32-S3** (1 mạch làm *BLE Sensor Beacon*, 1 mạch làm *Edge BLE-MQTT Gateway*; có hỗ trợ cấu hình mặc định cho `esp32`, `esp32c2`, `esp32c3`, `esp32s3`).
2. **01 × Cảm biến nhiệt độ & độ ẩm DHT11** (khuyến nghị gắn điện trở kéo lên `4.7 kΩ – 10 kΩ` giữa `VCC` và `DATA`).
3. **01 × Mạch STM32F103C8T6 (Blue Pill)** chạy xung nhịp hệ thống `72 MHz` (thạch anh ngoài `HSE 8 MHz`, PLL ×9).
4. **01 × Màn hình màu TFT LCD 1.8" ST7735** (độ phân giải `128×160`, chuẩn màu `RGB565`).
5. **01 × Mạch nạp ST-Link V2** (nạp và debug cho STM32 qua SWD).
6. **01 × Raspberry Pi 4** (hoặc máy chủ Linux) cài đặt **Mosquitto MQTT Broker**.

### 3.2. Bảng đấu nối chân (Pinout)

#### A. Node cảm biến (`sensor_ble_beacon` — ESP32-S3)
| Thiết bị ngoại vi | Chân ngoại vi | Chân ESP32-S3 | Ghi chú |
| :--- | :--- | :--- | :--- |
| **DHT11** | `DATA` | `GPIO4` | Open-drain + Pull-up |
| **DHT11** | `VCC` / `GND` | `3V3` / `GND` | Nguồn cấp 3.3V |

#### B. Kết nối giữa `edge_ble_mqtt_gateway` (ESP32-S3) và `receive_data` (STM32F103C8T6)
| ESP32-S3 (Gateway) | STM32F103C8T6 | Chức năng |
| :--- | :--- | :--- |
| `GPIO17` (`UART1_TX`) | `PA10` (`USART1_RX`) | Truyền khung dữ liệu MIN tốc độ `115200 bps` |
| `GND` | `GND` | **Bắt buộc** nối chung mass giữa 2 mạch |

#### C. Node hiển thị (`receive_data` — STM32F103C8T6 ↔ TFT ST7735 & ST-Link)
| Ngoại vi | Chân tín hiệu | Chân STM32F103C8T6 | Giao thức / Chế độ |
| :--- | :--- | :--- | :--- |
| **TFT ST7735** | `SCK` | `PA5` | `SPI1_SCK` (Master, 4.5 Mbits/s) |
| **TFT ST7735** | `SDA` (MOSI) | `PA7` | `SPI1_MOSI` |
| **TFT ST7735** | `CS` | `PB0` | `GPIO_Output` (Chip Select) |
| **TFT ST7735** | `A0` / `DC` | `PB1` | `GPIO_Output` (Data / Command) |
| **TFT ST7735** | `RST` | `PB10` | `GPIO_Output` (Hardware Reset) |
| **ST-Link V2** | `SWDIO` / `SWCLK` | `PA13` / `PA14` | `Serial Wire Debug (SWD)` |
| **I2C1** *(dự phòng)* | `SCL` / `SDA` | `PB6` / `PB7` | `I2C1` (100 kHz) |

---

## 4. Các giao thức truyền thông trong dự án

### 4.1. Giao thức 1-Wire (Đọc cảm biến DHT11)
- Chu kỳ đọc mặc định: `2000 ms` (giới hạn phần cứng tối thiểu `1000 ms` giữa hai lần đọc).
- Cơ chế kiểm tra lỗi bằng **Checksum 8-bit** và bảo vệ đa luồng bằng FreeRTOS Task + Queue/Mutex (`DHT11_OK = 0`, `DHT11_TIMEOUT_ERROR = -1`, `DHT11_CRC_ERROR = -2`).

### 4.2. Giao thức BLE Legacy Advertising (Broadcaster ↔ Observer)
- **Sensor Node (`ADV_TYPE_NONCONN_IND`):** Phát quảng bá không kết nối trên cả 3 kênh `37, 38, 39` với chu kỳ `500 ms – 1000 ms`, giúp tiết kiệm năng lượng và cho phép nhiều Gateway cùng thu nhận mà không cần ghép nối (pairing/connection).
- **Edge Gateway (`BLE_SCAN_TYPE_PASSIVE`):** Quét thụ động (`interval = 50 ms`, `window = 30 ms`), lọc gói tin chứa **16-bit Service UUID `0x181A`** (*Environmental Sensing*) và **Company ID `0xFFFF`**.
- **Định dạng gói dữ liệu quảng bá (Raw Advertising Data — 15 bytes):**

| Phần tử AD | Độ dài | AD Type | Giá trị / Ý nghĩa |
| :--- | :---: | :---: | :--- |
| **Flags** | `2` | `0x01` | `0x06` (LE General Discoverable, BR/EDR Not Supported) |
| **Complete 16-bit UUID** | `3` | `0x03` | `0x1A 0x18` (UUID `0x181A` - Environmental Sensing) |
| **Manufacturer Data** | `8` | `0xFF` | Company ID `0xFF 0xFF` (2B) + **Payload DHT11 (5B)** |

  *Chi tiết 5 bytes Payload DHT11 (Little-Endian):*
  - `Byte [0..1]` (`int16_t`): `Nhiệt độ × 10` (ví dụ: `28.4 °C` → `284`).
  - `Byte [2..3]` (`uint16_t`): `Độ ẩm × 10` (ví dụ: `65.0 %` → `650`).
  - `Byte [4]` (`int8_t`): Trạng thái cảm biến (`status`).

### 4.3. Giao thức UART + MIN (Microcontroller Interconnect Network v2.0)
- **Lớp vật lý:** `UART1` / `USART1`, tốc độ `115200 bps`, cấu hình `8N1`, không điều khiển luồng (`No Flow Control`).
- **Lớp liên kết (MIN Protocol):** Đóng khung bản tin nhị phân với header `0xAA 0xAA 0xAA`, cơ chế **Byte-Stuffing** chống trùng cờ đầu khung, kiểm tra toàn vẹn dữ liệu bằng **CRC-32** và bộ đệm vòng (**Ring Buffer**) kết hợp ngắt nhận UART trên STM32.
- **Cấu trúc Payload khung MIN (`MIN_ID = 0x01`, độ dài `13 bytes`):**

| Byte Offset | Kiểu dữ liệu | Trường | Mô tả |
| :---: | :---: | :--- | :--- |
| `0..5` | `uint8_t[6]` | `mac` | Địa chỉ MAC BLE của Sensor Node |
| `6` | `int8_t` | `rssi` | Cường độ tín hiệu thu BLE (dBm) |
| `7..8` | `int16_t` (LE) | `raw_temp` | Nhiệt độ × 10 (°C) |
| `9..10` | `uint16_t` (LE) | `raw_humi` | Độ ẩm × 10 (%RH) |
| `11` | `uint8_t` | `status` | Mã trạng thái đọc DHT11 |
| `12` | `uint8_t` | `seq` | Số thứ tự bản tin (`0..255`) để theo dõi mất gói |

### 4.4. Giao thức Wi-Fi STA & MQTTS (Mutual TLS Authentication)
- **Wi-Fi Coexistence:** Gateway chạy đồng thời Wi-Fi Station và BLE Observer trên cùng ăng-ten 2.4 GHz (bật chế độ `WIFI_PS_MIN_MODEM`), có cơ chế tự động kết nối lại nền (thử lại ngay tối đa `5 lần`, sau đó định kỳ mỗi `10 giây`).
- **MQTTS (Cổng `8884`):** Bảo mật kênh truyền bằng TLS xác thực hai chiều (**mTLS**) thông qua 3 chứng chỉ nhúng trực tiếp vào Flash khi biên dịch:
  - CA/Server Certificate: `certs/mosquitto.org.crt`
  - Client Certificate: `certs/client.crt`
  - Client Private Key: `certs/client.key`
- **Topics & Định dạng JSON:**
  - **Publish Topic:** `/Nhom4/dht11/data`
  - **Subscribe Topic:** `/Nhom4/dht11/cmd`
  - **Bản tin JSON mẫu:**
    ```json
    {
      "mac": "34:85:18:ab:cd:ef",
      "rssi": -54,
      "temp": 28.5,
      "humi": 64.0,
      "status": 0,
      "seq": 42
    }
    ```

### 4.5. Giao thức SPI (Điều khiển màn hình TFT ST7735)
- STM32 sử dụng `SPI1` ở chế độ Master (`Prescaler = 16` → `4.5 Mbits/s`, `CPOL = Low`, `CPHA = 1 Edge`) kết hợp các chân điều khiển `CS`, `A0 (DC)`, `RESET` để vẽ font `7x10` hiển thị thời gian thực các thông số: `Temp`, `Humi`, `RSSI`, `Stat`, `Seq` và `MAC`.

---

## 5. Cấu trúc thư mục dự án

```text
EnvBridge-IoT/
├── sensor_ble_beacon/              # [ESP-IDF] Firmware Node cảm biến phát BLE Beacon
│   ├── dht11/                      # Driver đọc cảm biến DHT11 & đóng gói payload 5-byte
│   ├── common/                     # Thư viện GPIO input/output dùng chung
│   └── main/app_main.c             # Khởi tạo BLE Broadcaster & task cập nhật dữ liệu quảng bá
│
├── edge_ble_mqtt_gateway/          # [ESP-IDF] Firmware Edge Gateway (BLE -> UART/MIN & MQTTS)
│   ├── common/
│   │   ├── min/                    # Giao thức đóng khung MIN v2.0 (CRC-32, byte-stuffing)
│   │   └── uart/                   # Cấu hình UART1 TX (GPIO17 @ 115200)
│   ├── protocol/
│   │   ├── ble/                    # BLE Observer quét và giải mã gói quảng bá UUID 0x181A
│   │   ├── wifi/                   # Quản lý kết nối Wi-Fi STA & tự động kết nối lại
│   │   └── app_mqtt/               # MQTTS Client (mTLS) + thư mục chứng chỉ certs/
│   └── main/app_main.c             # Luồng chính điều phối Queue từ BLE sang UART MIN & MQTTS
│
├── receive_data/                   # [STM32CubeIDE] Firmware STM32F103C8T6 nhận MIN & hiển thị TFT
│   ├── Core/                       # Mã nguồn chính (main.c), ngắt USART1, cấu hình HAL
│   ├── App/                        # Driver màn hình TFT ST7735 (TFT.c/h, FONT.c/h) & wrapper UART
│   ├── min_protocol/               # Thư viện giải mã khung MIN v2.0
│   ├── ring_buffer/                # Bộ đệm vòng lưu dữ liệu nhận từ ngắt UART
│   └── receive_data.ioc            # File cấu hình chân và xung nhịp STM32CubeMX
│
└── README.md
```

---

## 6. Hướng dẫn cài đặt và sử dụng

### Bước 1: Chuẩn bị môi trường ESP-IDF v5.3.6
Mở terminal và nạp biến môi trường của **ESP-IDF v5.3.6**:
```bash
. ~/esp/esp-idf/export.sh
idf.py --version
# Kết quả mong đợi: ESP-IDF v5.3.6
```

### Bước 2: Build và nạp Node cảm biến (`sensor_ble_beacon`)
1. Kết nối mạch ESP32-S3 thứ nhất với cảm biến DHT11 tại chân `GPIO4` (có thể đổi chân trong `sensor_ble_beacon/main/app_main.c` tại hàm `dht11_init(GPIO_NUM_4)`).
2. Biên dịch và nạp firmware:
   ```bash
   cd sensor_ble_beacon
   # Nếu đổi sang dòng chip ESP32 khác (vd: esp32, esp32c3), chạy: idf.py set-target <chip>
   idf.py build
   idf.py -p /dev/ttyACM0 flash monitor
   ```
3. Kiểm tra log serial: thông báo `Broadcaster started successfully` và dữ liệu `DHT11: T=... C, H=... %` xuất hiện mỗi 2 giây.

### Bước 3: Cấu hình, Build và nạp Edge Gateway (`edge_ble_mqtt_gateway`)
1. **Cấu hình Wi-Fi:** Mở `edge_ble_mqtt_gateway/protocol/wifi/wifi_sta.h` và cập nhật thông tin mạng của bạn:
   ```c
   #define WIFI_STA_SSID  "TEN_WIFI_CUA_BAN"
   #define WIFI_STA_PASS  "MAT_KHAU_WIFI"
   ```
2. **Cấu hình MQTTS Broker & Chứng chỉ:**
   - Mở `edge_ble_mqtt_gateway/protocol/app_mqtt/app_mqtt.h`, cập nhật địa chỉ IP/cổng của Mosquitto Broker và Topic:
     ```c
     #define MQTT_BROKER_URI        "mqtts://<IP_BROKER>:8884"
     #define MQTT_PUB_TOPIC_DATA    "/Nhom4/dht11/data"
     #define MQTT_DEFAULT_SUB_TOPIC "/Nhom4/dht11/cmd"
     ```
   - Đặt bộ chứng chỉ khớp với Broker vào `edge_ble_mqtt_gateway/protocol/app_mqtt/certs/` gồm: `mosquitto.org.crt` (CA cert), `client.crt` và `client.key`.
3. **Biên dịch và nạp firmware:**
   ```bash
   cd ../edge_ble_mqtt_gateway
   idf.py build
   idf.py -p /dev/ttyACM1 flash monitor
   ```

### Bước 4: Build và nạp Node hiển thị (`receive_data`) trên STM32CubeIDE
1. Mở **STM32CubeIDE**, chọn **File → Open Projects from File System...** → chọn thư mục `EnvBridge-IoT/receive_data` → bấm **Finish**.
2. **Quan trọng (nếu vừa copy project sang thư mục/máy khác):**
   - Chọn **Project → Clean...** để xóa các đường dẫn tuyệt đối cũ trong `Debug/`, sau đó bấm **Project → Build Project** (`Ctrl + B`).
   - Nếu nạp bằng mạch ST-Link khác với mạch ban đầu, vào **Run → Debug Configurations... → STM32 C/C++ Application → receive_data Debug → tab Debugger**, bỏ tích mục **ST-LINK S/N** (hoặc bấm **Scan** lại) rồi bấm **Debug / Run**.
3. Đấu dây `GPIO17` của ESP32-S3 Gateway vào `PA10` của STM32F103C8T6 và nối chung `GND`.

### Bước 5: Kiểm tra hoạt động toàn hệ thống
- **Trên màn hình TFT ST7735:** Hiển thị tiêu đề `NHOM 4` cùng các thông số cập nhật tức thời (`Temp`, `Humi`, `RSSI`, `Stat`, `Seq`, `MAC`).
- **Trên máy chủ / máy tính kiểm thử MQTTS:** Dùng `mosquitto_sub` để theo dõi dữ liệu JSON gửi lên Broker:
  ```bash
  mosquitto_sub -h <IP_BROKER> -p 8884 \
    --cafile edge_ble_mqtt_gateway/protocol/app_mqtt/certs/mosquitto.org.crt \
    --cert   edge_ble_mqtt_gateway/protocol/app_mqtt/certs/client.crt \
    --key    edge_ble_mqtt_gateway/protocol/app_mqtt/certs/client.key \
    -t "/Nhom4/dht11/data" -v
  ```
