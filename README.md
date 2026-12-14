# NewsTok

NewsTok là ứng dụng đọc tin ngắn theo dạng feed cuộn dọc. Repository hiện có frontend HTML/CSS/JavaScript và backend C++17.

## Backend hiện tại

- SQLite lưu bài báo, bình luận, tương tác và lịch sử collector. Khi database mới được tạo, dữ liệu cũ trong `backend/data/news.json` và `comments.json` được nhập một lần nếu bảng tương ứng đang trống.
- RSS collector dùng libcurl + TinyXML2 cho các feed VnExpress, Tuổi Trẻ và Thanh Niên; URL canonical duy nhất ngăn lưu bài trùng.
- Tóm tắt AI qua OpenAI Responses API là tùy chọn cấu hình bằng biến môi trường. Khi chưa có key hoặc API gặp lỗi, nội dung excerpt của RSS vẫn được giữ và trạng thái tóm tắt được đánh dấu.
- Các endpoint bài báo và Comments hiện hữu được giữ nguyên. Có thêm feed cursor, tương tác, trạng thái summary và endpoint quản trị có token.

Hướng dẫn build, chạy, cấu hình RSS/AI, schema, API và giới hạn hiện tại nằm trong [docs/backend-flow.md](docs/backend-flow.md).

## Build nhanh (Windows / MSYS2 UCRT64)

```powershell
cd backend
powershell.exe -NoProfile -ExecutionPolicy Bypass -File .\build.ps1
powershell.exe -NoProfile -ExecutionPolicy Bypass -File .\run.ps1
```

Chạy test backend bằng `build.ps1 -Test`. Backend mặc định lắng nghe tại `127.0.0.1:8080`; frontend chưa được chuyển sang gọi API trong giai đoạn này.
