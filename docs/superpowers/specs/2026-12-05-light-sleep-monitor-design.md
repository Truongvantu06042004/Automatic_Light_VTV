# Light Sleep Monitor Design

## Mục tiêu

Hiển thị bằng log serial bằng chứng ESP32-C3 đã thực sự vào Light Sleep mà không làm thay đổi cách điều khiển đèn, app RainMaker, nút nhấn, biến trở hoặc LDR hoạt động.

## Phạm vi

- Dùng callback Power Management của ESP-IDF để đếm lần vào/ra Light Sleep và cộng thời gian ngủ thực tế.
- In một bản tổng kết mỗi 10 giây: số lần vào, tổng thời gian ngủ, phần trăm thời gian ngủ trong chu kỳ và thời gian ngủ trung bình.
- Bật `CONFIG_PM_LIGHT_SLEEP_CALLBACKS` cùng với Power Management và tickless idle đang có.

## Ngoài phạm vi

- Không thêm Deep Sleep, không tắt đèn tự động và không thay đổi chính sách Wi-Fi/RainMaker.
- Không in log cho từng lần vào sleep, vì log liên tục sẽ làm giảm thời gian CPU có thể ngủ.

## Quyết định

Thêm một mô-đun `app_pm.c` riêng. `app_main.c` chỉ gọi `app_pm_init()` thay cho cấu hình PM trực tiếp. Cách này tách mã quan sát năng lượng khỏi luồng khởi động ứng dụng và tái sử dụng được khi demo.
