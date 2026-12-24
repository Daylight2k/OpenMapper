# 🎮 OpenMapper

**Ứng dụng gán nút tay cầm (Xbox / PlayStation / Nintendo) sang bàn phím & chuột trên Windows 10/11 — gọn nhẹ, trực quan, tự đổi profile theo từng game.**

![OpenMapper Mapping Studio](docs/images/mapping-studio.jpg)

---

## ⬇️ Tải về & Cài đặt (Không cần biết lập trình)

1. Vào trang **[Releases mới nhất](https://github.com/Daylight2k/OpenMapper/releases/latest)**.
2. Tải file bộ cài **`OpenMapper-...-windows-x64-setup.exe`**.
3. Mở file `.exe` để cài đặt và sử dụng ngay — không hiện cửa sổ dòng lệnh đen, không cần cài thêm phần mềm hỗ trợ.

> **Lưu ý khi Windows hiện cảnh báo SmartScreen (*"Windows protected your PC"*):** Vì OpenMapper là phần mềm mã nguồn mở miễn phí chưa mua chứng chỉ ký số thương mại (Code Signing Certificate), lần đầu mở bộ cài Windows sẽ hiện cảnh báo ứng dụng chưa nhận diện. Bạn chỉ cần bấm **More info (Thông tin thêm)** → **Run anyway (Vẫn chạy)** *(có thể đối chiếu mã băm trong file `SHA256SUMS.txt` đi kèm để yên tâm)*.

> **An toàn dữ liệu khi cập nhật:** Mọi profile và danh sách game của bạn được lưu riêng tại `C:\Users\<TênUser>\AppData\Roaming\OpenMapper\`, nên khi tải bản mới cài đè sẽ **giữ nguyên toàn bộ thiết lập cũ**.

---

## ✨ Tính năng chính

- **Mapping Studio trực quan:** Click trực tiếp lên hình tay cầm **Xbox** hoặc **DualSense** để gán phím bàn phím / chuột. Bấm nút trên tay cầm thật là đèn trên giao diện tự sáng theo để dễ nhận diện.
- **Tự động đổi profile theo game (Game Library):** Tự quét game **Steam / Epic** hoặc chọn file `.exe` trực tiếp từ máy, tự lấy ảnh bìa 3:4 và tự chuyển đúng bộ phím ngay khi bạn mở game.
- **Gợi ý mapping bằng AI (Miễn phí, không cần API Key):** Bấm **AI Suggest** để dùng Gemini ngay trên trình duyệt (hoặc dùng bộ gợi ý có sẵn offline) tạo layout tối ưu cho từng tựa game.
- **Chia sẻ bộ phím dễ dàng (Share / Import):** Copy mã ngắn `OM2:...` gửi cho bạn bè qua Discord / Messenger, hoặc dán mã của người khác để dùng ngay.
- **Kiểm tra & Cân chỉnh tay cầm:** Xem độ trôi cần analog, chỉnh deadzone, đường cong phản hồi (`Linear`, `Smooth`, `Aggressive`), và test rung trực tiếp.
- **An toàn tuyệt đối:** Nút **Emergency Stop** nhả toàn bộ phím/chuột ngay lập tức nếu cần, không bao giờ gây kẹt phím khi rút tay cầm hoặc đổi cửa sổ.

---

## 🚀 Hướng dẫn dùng nhanh (3 bước)

1. **Cắm tay cầm** (USB hoặc Bluetooth) và mở **OpenMapper** → kiểm tra tay cầm đã hiện trong mục **Controllers**.
2. Vào **Mapping Studio** → bấm nút trên tay cầm hoặc click trên hình để gán phím bàn phím/chuột → bấm **Apply (Hot Reload)**.
3. *(Tuỳ chọn)* Vào **Game Library** → bấm **Scan Steam & Epic** hoặc **Add Game (.exe)** → chọn profile cho từng game để tự động kích hoạt khi vào game.

---

## 💻 Dành cho lập trình viên (Tài liệu kỹ thuật)

Xem hướng dẫn kiến trúc và build từ mã nguồn trong thư mục [`docs/`](docs/ARCHITECTURE.md).
