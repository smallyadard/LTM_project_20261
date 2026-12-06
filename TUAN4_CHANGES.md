# Tuần 4 — lấy thông tin và ghi log

Hoàn thành hai hạng mục còn lại của rubric (tổng 20/20 điểm).

## Lấy thông tin, thông số từng loại thiết bị (2 điểm)
- Lệnh mới `INFO|app_id|token` (`common/protocol.h`, `device/handler.c` - cmd_info). Trả về `OK|KEY=VAL|...`, cần token như các lệnh điều khiển khác.
- Nội dung theo loại:
  - Cảm biến: SAL, O2, PH (giá trị đo).
  - Bơm: STATE, V, T, RUN_H, VOL.
  - Quạt: STATE, RUN, MANUAL, RPM, SCHED.
  - pH: STATE, PH, WCA, PHMIN, DOSES, LIME_KG.
  - Cho ăn: STATE, WF, TIMES, FED_N, FED_KG.
- Phía controller: menu 12 "Xem thông tin và thông số thiết bị" (`controller/main.c` - do_info, print_info) in nhãn tiếng Việt.
- Hàm định dạng ngược `params_format_*` (`common/params.c`) để đưa lịch về đúng dạng nhập vào.

## Ghi log hoạt động trên mỗi thiết bị (1 điểm)
- Module `device/devlog.c`, `device/devlog.h`: ghi file `<log_dir>/<ID>.log`, mỗi dòng có thời gian `YYYY-MM-DD HH:MM:SS`. Mặc định thư mục `logs/`, đổi bằng tham số `-L`.
- Ghi lại:
  - Mỗi lệnh nhận được: tên lệnh, ID ứng dụng, kết quả (OK hoặc ERR|mã lỗi).
  - Sự kiện tự động: quạt bật/tắt theo lịch hoặc chạy trực tiếp, bơm tự tắt sau T giờ, cho ăn theo lịch (kg), pH được phun (kg, pH trước khi phun).
  - Khởi động thiết bị.
- Không ghi mật khẩu, token hay tham số còn lại của lệnh. Xuống dòng trong nội dung bị thay bằng khoảng trắng để không giả mạo thêm dòng log.
- Cơ chế: `device_rt_t` có `log_fn` và `log_ctx` (`device/runtime.h`), các sự kiện gọi `rt_log`. Nếu không gắn `log_fn` (test) thì không ghi.

## File mới
`common/params.*` (định dạng ngược, bổ sung), `device/devlog.*`, `tests/test_format.c`, `tests/test_devlog.c`, `tests/test_info.c`, `tests/test_events.c`.

## File sửa
`common/protocol.h` (CMD_INFO), `common/params.h/.c`, `device/handler.c` (INFO, ghi log lệnh), `device/runtime.h/.c` (log hook và sự kiện), `device/config.h/.c` (-L), `device/main.c` (mở file log), `controller/main.c` (menu 12), `tests/test_client.c` (thêm INFO), `.gitignore` (thêm `logs/`).

## Kiểm thử
`make test` pass toàn bộ 17 bộ test. Đã chạy thử thiết bị thật: INFO trả đúng nội dung, log ghi đủ sự kiện và không chứa mật khẩu.
