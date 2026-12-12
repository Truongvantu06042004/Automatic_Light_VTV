# Kiểm tra trên board thật — RainMaker

Các bước sau cần board và tài khoản thật, chưa được xác nhận chỉ bằng build.

| Thử | Kết quả |
|---|---|
| Nạp bằng USB cả partition table/app | Boot được, có QR/tên PROV và PoP |
| Thêm trong ESP RainMaker qua BLE | Assisted claim thành công, Light gắn đúng tài khoản |
| Wi-Fi sai mật khẩu | Báo lỗi provisioning; reset Wi-Fi và ghép lại được |
| POWER/MODE | Chống dội; MODE bấm ngắn đổi mode khi thả |
| MODE giữ 5–dưới 10 giây, thả | Reset Wi-Fi, giữ cấu hình đèn, reboot và ghép lại |
| MODE giữ từ 10 giây, thả | Factory reset theo RainMaker; thêm lại thiết bị |
| Manual, biến trở bắt kịp rồi xoay | Đèn/OLED đổi ngay, app cập nhật sau chu kỳ báo cáo |
| Biến trở 30%, app đặt Brightness 80% | Không ghi đè 80% trước khi bắt kịp |
| Auto, xoay biến trở | Giữ Auto, không điều khiển bằng biến trở |
| Auto, app chỉnh Brightness | Chuyển Manual |
| Auto, app đổi Hue/Saturation | Đổi màu, giữ Auto |
| Một scene đổi cả Hue và Saturation | Giữ đúng cả hai trường, không mất cập nhật |
| Scene có Brightness + Auto Mode | Auto Mode được áp dụng sau Brightness |
| Tắt trong Auto rồi che LDR | Giữ tắt; bật lại theo môi trường |
| Hai điện thoại / local control cùng LAN | Cùng trạng thái, lệnh cuối theo hàng đợi |
| Mất Internet, cùng LAN | Local control RainMaker tùy hỗ trợ app; model/cache vẫn cập nhật |
| Mất Wi-Fi hoàn toàn | Nút, biến trở, Auto, RTC/OLED vẫn chạy |
| Set Time hợp lệ/không hợp lệ | Đặt đúng UTC+7 hoặc từ chối không đổi giờ |
| Timer, chỉnh giờ tiến/lùi | Phần còn lại không nhảy theo giờ đồng hồ |
| Timer, đổi mode | Không hủy timer |
| Timer hết | Tắt giữ mode, Auto không tự bật lại |
| Tắt thủ công khi timer chạy | Hủy timer |
| Mất điện có RTC/pin | Tiếp tục timer hoặc giữ tắt nếu đã quá hạn |
| Timer phục hồi nhưng thiếu giờ hợp lệ | Chờ giờ, đèn giữ tắt; hủy timer để dùng tiếp |
| Daily Schedule qua giờ bật/tắt | Đúng UTC+7, giữ mode, không chạy bù lúc boot/chỉnh giờ |
| Scheduling/Scenes chuẩn | Được app gửi, xử lý qua cùng callback; tránh xung đột lịch RTC |
| Insights dashboard | Đúng Node ID; thấy biến mode/sáng/LDR/RTC/timer và heap/Wi-Fi metrics |
| Insights sau reboot/crash thử nghiệm có kiểm soát | Thấy core dump summary nếu có core dump |
| OTA job đúng firmware | HTTPS tải slot còn lại, hiển thị trạng thái, reboot, giữ NVS/fctry |
| OTA file sai/hỏng hoặc mất mạng khi tải | Không kích hoạt ảnh chưa hợp lệ |
| Bản mới lỗi trước xác nhận | Rollback về bản trước |
| Mạng chậm sau OTA nhưng local khỏe | Xác nhận theo kiểm tra local, không rollback chỉ vì thiếu Internet |
| Theo dõi lâu với Auto/biến trở | Không ghi NVS theo từng mẫu; báo cáo cloud có giới hạn tốc độ |

Xác nhận điện áp, nguồn WS2812, thứ tự GRB và hiệu chuẩn LDR trước thử. AO hở vẫn có thể trả số ADC nên sensor_valid không chứng minh dây analog còn tốt.
