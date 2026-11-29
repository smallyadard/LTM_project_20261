# Tuần 3 — thay đổi theo kế hoạch commit

Giao thức TCP (CMD|arg|...) được mô tả đầy đủ trong `common/protocol.h`.

## Phía A (thiết bị)
| Commit | Nội dung | File chính |
|---|---|---|
| 11 | CONNECT handler: kiểm tra mật khẩu, trả thông tin thiết bị | `device/handler.c` (cmd_connect) |
| 12 | Token ngẫu nhiên theo ID ứng dụng | `device/auth.c`, `device/auth.h` |
| 13 | (controller) kết nối: gửi mật khẩu + ID app, lưu token | `controller/device_client.c` (dc_connect), `controller/main.c` (do_connect), `controller/tank_store.c` (dòng APP) |
| 14 | Mọi lệnh điều khiển qua kiểm tra token | `device/handler.c` (check_auth), `controller/device_client.c` (dc_send) |
| 15 | Đổi mật khẩu hai phía | `device/handler.c` (cmd_passwd), `controller/main.c` (do_passwd) |

## Phía B (điều khiển và thông số)
| Commit | Nội dung | File chính |
|---|---|---|
| 11 | Bật/tắt hai phía | `device/handler.c` (cmd_power), `controller/main.c` (do_power) |
| 12 | Thiết lập V, T (bơm), C và lịch (quạt) | `device/handler.c` (cmd_setpump, cmd_setaerator), `controller/main.c` (do_params), `common/params.c` |
| 13 | Thiết lập Wca, pHmin, Wf, lịch cho ăn | `device/handler.c` (cmd_setph, cmd_setfeeder), `common/params.c` |
| 14 | Bộ lập lịch thực thi theo thời gian | `device/runtime.c` (device_rt_tick), `device/main.c` (vòng lặp chính) |
| 15 | Điều khiển trực tiếp, không phá lịch | `device/handler.c` (cmd_run, cmd_feed), `device/sim_feeder.c` (sim_feed_now), `controller/main.c` (do_direct) |

## Ghi chú
- Quạt chạy khi `RUN ON` (chạy trực tiếp) hoặc khi đang bật và nằm trong khoảng lịch. Hai cách độc lập nên `RUN OFF` không xoá lịch.
- Cho ăn trực tiếp (`FEED`) không thay đổi lịch cho ăn.
- Khi tắt thiết bị (`POWER OFF`) thì ngừng lịch và tắt chạy trực tiếp; bật lại không bù các mốc đã qua.
- Tham số `-s` của thiết bị là hệ số tăng tốc thời gian bơm (demo), ví dụ `-s 3600` để 1 giây thực = 1 giờ mô phỏng.
- Controller có thêm menu quét và thêm thiết bị vào hồ (cần để có thiết bị kết nối được).
- Token được lưu trong `data/tanks.dat`, ID ứng dụng lưu dòng `APP|id` cùng file đó.

## Kiểm thử
`make test` chạy toàn bộ test (cũ + mới): params, handler (xác thực, đổi mật khẩu, lệnh theo loại thiết bị), runtime (lịch, bơm, pH, tốc độ), client (kết nối TCP với thiết bị thật trong tiến trình con).
