# Smart Light — ESP32-C3 + ESP RainMaker

Dự án dùng **ứng dụng ESP RainMaker** để điều khiển và đồng bộ, không có giao diện web riêng. Phần cứng: ESP32-C3, WS2812, biến trở, LDR AO/DO, OLED SSD1306 và RTC DS3231.

## Các phần của book đã tích hợp

| Phần trong book | Thành phần của project |
|---|---|
| GPIO/nút bấm | POWER, MODE, chống dội, thao tác reset |
| Driver đèn | HSV từ book, backend WS2812 RMT thay PWM 5 kênh theo phần cứng thực tế |
| Wi-Fi | Component app_wifi lấy từ book, kết nối lại khi mất Wi-Fi |
| Network configuration | BLE provisioning, QR/PoP và assisted claiming trong app RainMaker |
| RainMaker | Lightbulb, Power/Brightness/Hue/Saturation, Auto Mode và trạng thái cảm biến/RTC |
| Project optimize | Dynamic frequency scaling, tickless idle/light sleep; driver RMT/I2C tự quản lý khóa PM |
| ESP Insights | Dùng MQTT RainMaker, error/warning/event, 6 biến Smart Light gọn và core dump summary |
| OTA | RainMaker HTTPS OTA theo MQTT topics, hai slot, kiểm tra ảnh, retry và rollback |

Có thêm RainMaker Scenes, Scheduling, Timezone và System service (reboot/reset Wi-Fi/factory reset). TCP/UDP/CoAP trong test_case là các ví dụ giao thức riêng, không cần mở thêm server để sử dụng app RainMaker.

## Chức năng và quy tắc

- **Manual:** biến trở chỉnh sáng sau khi bắt kịp mức đã lưu. App chỉnh Brightness sẽ chuyển sang Manual. Nút MODE đổi Manual/Auto.
- **Auto:** LDR quyết định độ sáng; biến trở không tác động. Đổi màu giữ Auto. Đổi Brightness trên app chuyển Manual.
- **Power:** nút và app bật/tắt được trong cả hai mode. Tắt giữ mode và có quyền ưu tiên hơn cảm biến; Auto không tự bật lại.
- **Đồng bộ:** model là nguồn trạng thái chung. Biến trở/nút/cảm biến/RTC cập nhật cache tham số RainMaker; thay đổi Power quan trọng (bao gồm lịch RTC bật/tắt) được gửi về cloud sau tối đa khoảng 1 giây, còn đồng bộ định kỳ vẫn giới hạn để tránh làm đầy MQTT. Local control của RainMaker cũng đọc cùng cache khi cùng LAN. Đây là giao thức nội bộ của RainMaker, không phải trang web điều khiển.
- **Bắt kịp biến trở:** ví dụ app đặt 80% khi biến trở ở 30%, đèn giữ 80%; xoay tới gần/đi qua 80% mới tiếp quản. Dung sai 3%. Pot Captured cho biết đã tiếp quản hay chưa.
- **Đổi nhiều giá trị cùng lúc:** Hue và Saturation được xử lý độc lập trong queue để tránh mất màu khi một request có nhiều tham số. Với scene chứa cả Brightness và Auto Mode, Auto Mode được áp dụng sau; Power cuối cùng, nên OFF hủy timer cùng request.
- **NVS:** lưu mode, power, màu, mức Manual, lịch RTC và thời điểm kết thúc timer. Không ghi flash theo mỗi mẫu Auto. Chuyển biến trở được gộp ghi sau 1,5 giây yên; power/timer lưu ngay.

## Đấu dây mặc định

Đổi tại `idf.py menuconfig` → **Smart Light**. Đây là GPIO chip, cần đối chiếu đúng board.

| Thiết bị | Chân | GPIO |
|---|---|---:|
| WS2812 (24 LED) | DIN | 8 |
| Nút POWER ngoài | GPIO nối qua nút xuống GND | 10 |
| Nút MODE/BOOT | GPIO nối qua nút xuống GND; một nhấn đổi Manual/Auto | 9 |
| Biến trở | Chân giữa | 1 / ADC1_CH1 |
| LDR module | AO | 0 / ADC1_CH0 |
| OLED + DS3231 | SDA | 3 |
| OLED + DS3231 | SCL | 4 |

LDR dùng 3,3 V/GND; DO bỏ trống. Biến trở hai đầu 3,3 V/GND. Không đưa AO 5 V vào ESP32. ADC có thể bão hòa trước 3,3 V nên đoạn cuối biến trở có thể cùng là 100%.

OLED mặc định 0x3C và RTC DS3231 0x68 dùng cùng I2C, pull-up về 3,3 V. RTC là cấu hình tạm chọn vì chưa xác nhận module thực tế; có thể tắt driver RTC nếu chưa có.

Mặc định **24 LED WS2812**, giới hạn sáng vật lý 30%. Đổi số LED/chân/cap theo đèn và nguồn. WS2812 cần nguồn phù hợp, GND chung và chuyển mức DIN nếu module yêu cầu. GPIO8/9 là chân strapping; không ép sai mức lúc reset, không giữ BOOT khi cấp nguồn. Giữ GPIO18/19 cho USB và GPIO20/21 cho UART.

## Build và nạp lần đầu

Mở riêng thư mục smart_light_project trong VS Code ESP-IDF hoặc terminal ESP-IDF 5.4.4:

```powershell
idf.py set-target esp32c3
idf.py menuconfig
idf.py build
idf.py -p COM7 flash monitor
```

Thay COM7 bằng cổng thật. Script của máy hiện tại: `./build.ps1` hoặc `./build.ps1 -IdfArguments @('-p','COM7','flash','monitor')`.

Yêu cầu flash ít nhất **4 MB**. Hai app slot giữ nguyên địa chỉ của bản trước (0x20000 và 0x200000), thêm partition **fctry** 64 KB tại 0x3F0000 cho danh tính RainMaker. **Lần chuyển từ bản web sang RainMaker cần nạp bằng USB (`idf.py flash`) để cập nhật partition table**, không chỉ OTA file app cũ. Không cần xóa toàn bộ flash; không tự xóa NVS đang có.

Các component đã vendored tại components, CMake tắt component manager cho snapshot này; không cần RAIMAKER_PATH và không tải thư viện mới khi build. Không sao chép chứng chỉ thiết bị hay tài khoản từ board khác; assisted claiming tạo danh tính riêng khi onboarding.

## Thêm thiết bị trong ESP RainMaker

1. Nạp firmware, mở serial monitor.
2. Mở ứng dụng **TVT RainMaker** trên điện thoại, đăng nhập, chọn thêm thiết bị.
3. Quét QR provisioning in trong serial hoặc dùng tên `PROV_xxxxxx` và PoP được in ra. Cho phép Bluetooth/quyền cần thiết trên điện thoại.
4. Chọn mạng **Wi-Fi 2,4 GHz** và nhập mật khẩu. Điện thoại cần Internet để assisted claiming và gắn thiết bị vào tài khoản.
5. Sau khi hoàn tất, thiết bị Light xuất hiện; BLE provisioning được giải phóng để tiết kiệm RAM. Các lần sau kết nối bằng Wi-Fi đã lưu.

PoP lấy từ MAC (8 ký tự hex) để board mới không cần blob random nhà máy. Mật khẩu Wi-Fi không được ghi vào log. Không có AP SmartLight-C3 hay trang 192.168.4.1 trong bản này.

Nút POWER ngoài GPIO10 bật/tắt ngay khi nhấn. Nút MODE/BOOT GPIO9: nhấn một lần đổi ngay giữa Manual và Auto; không bật/tắt đèn. Giữ 5–dưới 10 giây rồi thả để reset Wi-Fi và reboot; giữ từ 10 giây rồi thả để factory reset. Factory reset xóa cấu hình ứng dụng và thông tin liên kết theo cơ chế RainMaker; có thể cần xóa node cũ trong tài khoản rồi thêm lại. Chỉ giữ BOOT sau khi firmware đã boot, không giữ BOOT khi reset nguồn.

## Các điều khiển trên app

Tên trường dùng tiếng Anh để tương thích app tiêu chuẩn; giao diện cụ thể tùy phiên bản ứng dụng.

| Tham số | Ý nghĩa |
|---|---|
| Power | Bật/tắt, giữ mode |
| Auto Mode | ON = Auto, OFF = Manual |
| Brightness | Trong Manual là mức người dùng chọn; trong Auto theo đầu ra; sửa sẽ vào Manual |
| Hue / Saturation | Màu HSV; saturation 0% là trắng |
| Countdown Seconds | Nhập số giây 1–604800; nhập 0 để hủy. Khi đang chạy hiển thị phần còn lại |
| Daily Schedule | Bật lịch RTC hằng ngày |
| On Time / Off Time | Giờ Việt Nam, định dạng HH:MM, nên đặt hai giờ khác nhau |

Brightness hiển thị cùng một quy tắc trên TVT RainMaker và ESP Insights: Manual hiển thị mức Manual đã lưu, còn Auto hiển thị độ sáng đầu ra do LDR quyết định. Các trạng thái kỹ thuật như LDR, RTC, biến trở, OTA và Storage chỉ còn trong OLED/serial/ESP Insights, không làm rối màn hình Light. Tham số Brightness/Hue/Saturation dùng loại chuẩn RainMaker để app có widget phù hợp.

## RTC, timer và hai loại lịch

DS3231 lưu UTC. RainMaker đồng bộ SNTP rồi gửi giờ về controller để ghi RTC. Set Time đặt cả giờ hệ thống và RTC nếu có. Nếu không có RTC, giờ hệ thống vẫn đặt được nhưng không giữ qua mất điện.

Timer dùng thời gian đơn điệu khi đang chạy, nên chỉnh giờ không làm thay đổi thời gian còn lại. Đổi mode không hủy timer; tắt thủ công hủy timer. Hết timer giữ đèn tắt. Đặt timer không tự bật đèn.

Khi có RTC hợp lệ, timer đã lưu được khôi phục sau mất điện; quá hạn thì tắt. Nếu timer đã lưu nhưng RTC chưa hợp lệ, giữ đèn tắt và chờ đặt/đồng bộ giờ; có thể hủy timer bằng Countdown Seconds = 0. Timer bắt đầu khi chưa có giờ thực sẽ không khôi phục được sau mất nguồn cho đến khi có giờ và mốc kết thúc được lưu.

- **Lịch RTC riêng:** Daily Schedule + On Time/Off Time. Chạy trong firmware khi offline, không chạy bù lịch đã lỡ. Luôn dùng UTC+7.
- **Scheduling/Scenes chuẩn RainMaker:** hỗ trợ lịch/scene qua service của RainMaker, theo timezone cài trong app, mặc định Asia/Ho_Chi_Minh. Tránh đặt lịch chuẩn và lịch RTC xung đột. Lịch bật tương lai có thể bật lại sau một lần tắt thủ công/hết timer.

## ESP Insights

Sau kết nối MQTT đầu tiên và khi Node ID cuối cùng đã được cấp, firmware bật Insights qua chính transport MQTT của RainMaker. Không cần thêm auth key HTTPS trong firmware. Dữ liệu giữ log error/warning/event, core dump summary và 6 biến Smart Light: Mode, Power, Brightness, Hue, Saturation và Recent light sleep. Biến được lấy mẫu mỗi 5 giây; Insights tự gom và gửi theo chu kỳ, không gửi theo mỗi mẫu ADC.

Mở dashboard **ESP Insights** bằng tài khoản/quyền có quyền xem node RainMaker tương ứng. Việc xuất hiện node và truy cập dữ liệu phụ thuộc quyền của dịch vụ/tài khoản. Firmware không tự tạo tài khoản hay cấp quyền dashboard. Đã bật assisted claiming thay vì self claiming để phù hợp cách dùng Insights của book.

Mất mạng sau khi đã bật Insights: điều khiển local vẫn chạy; diagnostics dùng buffer giới hạn, không lưu lịch sử vô hạn. Không chèn log lỗi giả hoặc lệnh abort định kỳ như bài thực nghiệm trong book.

### Đưa firmware lên ESP Insights

Mỗi firmware cần một gói symbol đúng với **chính phiên bản đã nạp** để Dashboard giải mã địa chỉ lỗi thành tên file và dòng mã. Sau khi build bản `v1.1.6`, upload file `build_ota_1_1_6/smart_light_project-v1.1.6.zip` trong **ESP Insights → Firmware Packages**. Không upload `.bin` vào mục này.

Firmware `v1.1.6` gửi đúng 6 biến Smart Light: `Control mode` (Manual/Auto), `Light power`, `Brightness`, `Hue`, `Saturation` và `Recent light sleep`. Lần mẫu đầu tiên được xếp gửi ngay sau khi ESP Insights sẵn sàng; các mẫu sau cách nhau 5 giây. Trang **Metrics** nhận 3 chuỗi dữ liệu: Brightness, Hue và light-sleep percent. Các metric/variable hệ thống Wi-Fi, IP và heap đã tắt để Report gọn hơn; log error/warning/event vẫn được gửi.

Nếu log `Light sleep` có `exit +0`, firmware `v1.1.6` sẽ in ngay danh sách **active PM locks**. Dòng đó cho biết chính xác Bluetooth provisioning, Wi-Fi, I2C hay RMT có đang ngăn automatic light sleep hay không. Task in lock statistics được cấp 4 KiB stack để tránh stack-protection reboot. Sau khi nạp, giữ board kết nối Wi-Fi/MQTT và chờ 1–2 phút để cloud đồng bộ dữ liệu. Mở khoảng thời gian có chứa thời điểm mới nhất trên Dashboard. Lỗi có timestamp cũ chỉ được giải mã nếu còn file ZIP được build đúng từ firmware cũ; việc nạp `v1.1.6` không thể sửa ngược lịch sử đó.

## OTA qua RainMaker

Ba firmware OTA đã được cố định để demo thay đổi giao diện điều khiển trong TVT RainMaker:

| Version | Điều khiển trên màn hình Light |
| --- | --- |
| `1.1.6` | Power, Brightness, Hue và Saturation đầy đủ |
| `1.1.7` | Brightness bị ẩn có chủ đích; Hue/Saturation vẫn có |
| `1.1.8` | Hue và Saturation bị ẩn có chủ đích; Brightness trở lại |

Chạy trong **ESP-IDF PowerShell** để tạo sẵn cả ba file:

```powershell
cd D:\PBL5\book-esp32c3-iot-projects-main\smart_light_project
powershell -ExecutionPolicy Bypass -File .\build_ota_variants.ps1
```

Kết quả là `ota_images/smart_light_project-1.1.6.bin`, `...-1.1.7.bin` và `...-1.1.8.bin`. Flash USB lần đầu bằng `1.1.6`; sau đó upload **file `.bin`** tương ứng ở **ESP RainMaker Dashboard → Firmware images**, đặt Type/Model khớp node `Lightbulb`, tạo OTA job cho node và chờ board reboot. Không upload các file `.bin` này vào ESP Insights Firmware Packages; Insights dùng file ZIP symbol riêng.

Trình tự demo: `1.1.6 → 1.1.7 → 1.1.8 → 1.1.6`. Khi quay về `1.1.6`, Brightness, Hue và Saturation đều đăng ký lại nên xuất hiện đầy đủ; giá trị đèn đã lưu trong NVS không bị xóa. RainMaker chỉ từ chối image có **cùng** version, vì vậy quay `1.1.8 → 1.1.6` vẫn hợp lệ. Monitor sẽ in `Firmware version ...` cùng `Brightness=...` và `Colour=...`; lúc update sẽ có log `RainMaker OTA: starting` và `firmware written`.

TVT RainMaker tương thích sẵn với firmware này: app có quét QR, BLE và Security 1; firmware cũng xuất QR provisioning v1, prefix `PROV_`, BLE và Security 1. Không cần đổi code app. Nếu board đã được ghép Wi-Fi/RainMaker thì chỉ cần OTA; chỉ quét QR khi thêm board mới hoặc sau factory reset.

Agent nhận job qua MQTT, tải HTTPS có kiểm tra chứng chỉ, kiểm tra header/tên project/phiên bản theo thư viện RainMaker, ghi slot còn lại và reboot. Giữ cấu hình NVS, danh tính fctry và trạng thái timer. OLED và OTA Status phản ánh tiến độ; nếu cloud không gửi filesize, phần trăm có thể giữ 0 cho tới hoàn tất.

Rollback dùng cơ chế RainMaker/bootloader. Firmware mới được xác nhận sau 5 giây khi RainMaker đã khởi tạo thành công, vòng điều khiển local còn hoạt động và driver đèn không báo lỗi; Internet chậm/vắng không phải lý do rollback. Lỗi trước xác nhận/reset khi pending có thể quay về bản trước. Không tự phát hiện mọi lỗi chức năng sau khi đã xác nhận.

## Kiểm thử

Policy test chạy trực tiếp app_model.c và app_remote.c của firmware trên compiler máy tính:

```powershell
cmake -S tests -B build/host-tests
cmake --build build/host-tests --config Debug
ctest --test-dir build/host-tests -C Debug --output-on-failure
```

Kiểm tra trên board theo tests/ACCEPTANCE.md: ghép nối thật, hai điện thoại, biến trở/Auto, mất Wi-Fi, RTC/mất điện, dashboard Insights, OTA và rollback. Build và kiểm thử policy không thay thế các kiểm tra phần cứng/cloud này.

