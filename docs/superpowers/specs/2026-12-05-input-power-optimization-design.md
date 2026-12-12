# Input Power Optimisation Design

## Mục tiêu

Tạo khoảng rảnh tối thiểu 30 ms cho automatic Light Sleep trong khi vẫn giữ nguyên chức năng nút nguồn, nút đổi chế độ, biến trở Manual và LDR Auto.

## Vấn đề

Input task hiện quét cả GPIO và hai ADC mỗi 20 ms. Với ngưỡng tickless idle 30 ms, CPU không có khoảng rảnh đủ dài; log xác nhận `enter +0` và `slept 0%`.

## Thiết kế đã chọn

- GPIO10 (Power) và GPIO9 (Mode) dùng ngắt cả hai cạnh, rồi được debounce trong input task sau 30 ms ổn định.
- Một hàng đợi ISR đánh thức input task ngay khi có nút nhấn; không còn vòng lặp polling nút mỗi 20 ms.
- Manual: lấy trung bình 8 mẫu biến trở GPIO1 mỗi 250 ms. Không đọc LDR.
- Auto: lấy trung bình 8 mẫu LDR GPIO0 mỗi 500 ms. Không đọc biến trở.
- Giữ nguyên ngữ nghĩa nút Mode: nhấn ngắn đổi Manual/Auto, giữ 5--10 giây reset Wi-Fi, giữ từ 10 giây factory reset.

## Ngoài phạm vi

- Không đổi chân phần cứng, điều khiển RainMaker, OTA, lịch hẹn hay Deep Sleep.
- Không xử lý Auto khi LDR chưa được nối: Auto vẫn cần phần cứng LDR hợp lệ.
