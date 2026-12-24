# 🎮 OpenMapper

**Ứng dụng gán nút tay cầm (Xbox / PlayStation / Nintendo / 8BitDo) sang bàn phím, chuột và tay cầm Xbox 360 ảo trên Windows 10/11 — gọn nhẹ, trực quan, tự đổi hồ sơ theo từng game.**

![OpenMapper Mapping Studio](docs/images/mapping-studio.jpg)

---

## ⬇️ Tải về & Cài đặt

1. Vào trang **[Releases mới nhất](https://github.com/Daylight2k/OpenMapper/releases/latest)**.
2. Tải file bộ cài **`OpenMapper-...-windows-x64-setup.exe`**.
3. Mở file `.exe` để cài đặt và sử dụng ngay — không hiện cửa sổ dòng lệnh đen, chạy ngầm gọn nhẹ dưới khay hệ thống (System Tray).

> **Lưu ý khi Windows hiện cảnh báo SmartScreen (*"Windows protected your PC"*):** Vì OpenMapper là phần mềm mã nguồn mở miễn phí chưa mua chứng chỉ ký số thương mại, lần đầu mở bộ cài Windows sẽ hiện cảnh báo ứng dụng chưa nhận diện. Bạn chỉ cần bấm **More info (Thông tin thêm)** → **Run anyway (Vẫn chạy)** *(có thể đối chiếu mã băm trong file `SHA256SUMS.txt` đi kèm để yên tâm)*.

> **An toàn dữ liệu & Tự động cập nhật:** Mọi hồ sơ và danh sách game được lưu riêng tại `C:\Users\<TênUser>\AppData\Roaming\OpenMapper\`. Bạn có thể kiểm tra & cập nhật bản mới ngay trong mục **Cài đặt** (tự xác minh SHA-256, giữ nguyên dữ liệu cũ và tự xóa file cài đặt sau khi cập nhật xong).

---

## ✨ Tính năng chính

- **Mapping Studio trực quan (Cơ bản & Nhiều hành động):**
  - Mặc định ở chế độ **Cơ bản (1 Click)** cực kỳ đơn giản — bấm nút là giữ phím theo đúng thao tác tay cầm (độ trễ 0ms).
  - Chuyển sang **Nhiều hành động (Multi-Action)** để gán tới **5 hành động khác nhau trên cùng 1 nút**: `Click`, `Hold`, `Double Click`, `Double Click Hold`, `Triple Click` kèm mục **Nâng cao (ms)** chỉnh thời gian từng kiểu nhấn.
- **Gán cần Analog linh hoạt (LS / RS):**
  - **Cần trái (LS):** gán làm phím di chuyển **WASD / Phím mũi tên**, chuột hoặc cần ảo.
  - **Cần phải (RS):** gán di chuột mượt mà (tích lũy sub-pixel), có tùy chọn **Rung cảm giác di chuột (Haptic)** theo độ lệch cần gạt.
- **Hỗ trợ nhiều tay cầm cùng lúc:** Phân biệt và chuyển đổi từng tay cầm ngay trong **Tổng quan**, **Tay cầm** (có hình minh họa trực quan) và **Mapping Studio**. Hỗ trợ **Xbox (360 / One / Series / Elite)**, **DualSense / DualSense Edge**, **DualShock 4 (USB/BT)**, **Switch Pro**, **8BitDo** và tay cầm HID phổ thông.
- **Tự động đổi hồ sơ theo game (Thư viện Game):** Quét game **Steam / Epic** hoặc chọn file `.exe` trực tiếp, tự tìm ảnh bìa 3:4, chống chuyển chập chờn khi Alt+Tab và tự quay về hồ sơ Desktop khi thoát game.
- **Gợi ý mapping bằng AI (Miễn phí, không cần API Key):** Bấm **Gợi ý AI** để dùng Gemini trên trình duyệt tạo bộ phím tối ưu cho từng tựa game (hỗ trợ cả gán nhiều hành động trên 1 phím & LS → WASD).
- **Chia sẻ & Sao lưu hồ sơ:** Chia sẻ nhanh bằng mã `OM2:...`, xuất/nhập JSON, tự động sao lưu trước khi ghi đè.
- **Tay cầm Xbox 360 ảo & HidHide (tuỳ chọn):** Tự nhận driver `ViGEmBus` nếu máy đã cài để xuất tay cầm Xbox 360 ảo cho game, kèm hỗ trợ ẩn tay cầm gốc an toàn qua `HidHide`.
- **Đa ngôn ngữ & An toàn tuyệt đối:** Hỗ trợ Tiếng Việt, English, 日本語, 한국어, 中文. Chỉ chạy 1 cửa sổ duy nhất (Single-Instance), nút **Dừng / Bắt đầu** nhả ngay toàn bộ phím/chuột đang giữ, không bao giờ kẹt phím khi rút tay cầm hay tắt app.

---

## 🚀 Hướng dẫn dùng nhanh (3 bước)

1. **Cắm tay cầm** (USB hoặc Bluetooth) và mở **OpenMapper** → kiểm tra tay cầm trong trang **Tay cầm** (hoặc chọn nhanh ngay trên **Tổng quan**).
2. Vào **Mapping Studio** → bấm nút trên tay cầm hoặc click trên hình để gán phím (bật **Nhiều hành động** nếu muốn gán thêm `Hold` / `Double Click` / `Double Click Hold` / `Triple Click`, chỉnh **LS → WASD** & **RS → Chuột** ở cột phải) → bấm **Áp dụng**.
3. *(Tuỳ chọn)* Vào **Thư viện Game** → bấm **Quét Steam & Epic** hoặc **Thêm Game (.exe)** → chọn hồ sơ cho từng game và bật **Tự đổi hồ sơ**.

---

## 💻 Dành cho lập trình viên (Tài liệu kỹ thuật)

Xem hướng dẫn kiến trúc và build từ mã nguồn trong thư mục [`docs/`](docs/ARCHITECTURE.md).
