# Nguồn và bản tích hợp RainMaker

- Nền: book-esp32c3-iot-projects-main trong workspace; tái sử dụng app_wifi, cách khởi tạo RainMaker và OTA/Insights ở các chương 5, 7, 8.
- app_light.c chuyển HSV dựa trên driver Espressif của book, thay PWM bằng WS2812 theo phần cứng người dùng. led_strip 2.5.5 giữ license gốc.
- esp_rainmaker 1.17.0 lấy từ repository esp-rainmaker trong workspace; ESP Insights/Diagnostics 1.3.4 và esp_diag_data_store 1.1.1 lấy từ bộ cài đầy đủ tại D:/App/ESP-IDF/Espressif/esp-rainmaker/components/esp-insights/components, đúng bộ mà ví dụ 7_insights đang tham chiếu.
- Các phụ thuộc chung lấy nguyên từ managed_components của book/device_firmware/7_insights, đổi tên thư mục espressif__NAME thành NAME để dùng như local components. CMake tắt component manager, giữ snapshot local và các license/metadata nguồn.
- Component app_wifi bản sao được chỉnh: không log mật khẩu Wi-Fi, giải phóng BLE provisioning ở NETWORK_PROV_END. Dùng POP_TYPE_MAC để board mới không phụ thuộc blob random nhà máy.
- app_cloud.c dùng bulk callback RainMaker, kiểm tra miền giá trị qua app_remote.c và gửi vào queue controller. Không điều khiển đèn trực tiếp từ callback cloud.
- app_diagnostics.c dựa vào transport MQTT trong rmaker_app_insights của book. Khởi tạo sau claim/kết nối MQTT đầu tiên để lấy đúng Node ID, dùng RAM nội của C3 và kiểm tra lỗi API.
- app_ota.c bọc callback HTTPS OTA chuẩn RainMaker, giữ metadata, retry, image validation, reboot và rollback; thêm lưu trạng thái và hiển thị tiến độ từ sự kiện ESP HTTPS OTA.
- Toàn bộ web UI, HTTP API và test giao diện web của bản 1.0 đã gỡ. Không còn nguồn app_web.c trong firmware. Local-control service nội bộ của RainMaker được dùng cho app trên LAN.
- PM dùng ESP-IDF dynamic frequency scaling/tickless idle; khóa clock cho truyền WS2812/I2C do driver ESP-IDF quản lý.
- Phần mới: state model, soft takeover, LDR, DS3231/OLED, lịch/timer, command validation và host tests. Những file gốc trong book không bị chỉnh.
- Dependency từng được component manager tự nối đã chuyển sang CMake trong bản sao: rmaker_common, rmaker_console, rmaker_time_sync, rmaker_system_ctrl, esp_schedule và esp_rainmaker. Không sửa mã gốc trong book.

