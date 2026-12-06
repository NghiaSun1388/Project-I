# NewsTok - Project I

NewsTok là ứng dụng web đọc tin tức ngắn với trải nghiệm News Feed cuộn dọc tương tự TikTok. Người dùng có thể khám phá bài viết theo chủ đề, tìm kiếm, thích, lưu và xem phần tóm tắt chi tiết.

## Phạm vi MVP
- Trang khám phá tin tức dạng thẻ.
- Lọc theo chủ đề và tìm kiếm nội dung.
- News Feed cuộn dọc với hiệu ứng scroll snap.
- Thích và lưu bài viết; trạng thái được lưu trong `localStorage` của trình duyệt.
- Hộp thoại xem nội dung tóm tắt và liên kết nguồn tham khảo.
- Giao diện responsive cho máy tính, máy tính bảng và điện thoại.

## Công nghệ
- **Frontend:** HTML5, CSS3, JavaScript thuần (Vanilla JS).
- **Backend định hướng:** C++ (Crow framework) — chưa kết nối trong phiên bản Frontend MVP này.
- **Dữ liệu hiện tại:** Mảng dữ liệu mẫu trong `frontend/js/script.js`.

## Chạy dự án
Không cần cài thư viện hoặc chạy lệnh build. Mở `frontend/index.html` bằng trình duyệt hoặc dùng Live Server trong VS Code để có trải nghiệm phát triển thuận tiện hơn.

## Cấu trúc thư mục
```text
NewsTok/
├── frontend/
│   ├── css/
│   │   └── style.css
│   ├── js/
│   │   └── script.js
│   └── index.html
└── README.md
```

## Lưu ý
Nội dung bài báo và thời gian cập nhật hiện là dữ liệu minh họa phục vụ phát triển giao diện. Liên kết nguồn trong dữ liệu là trang tham khảo của các tổ chức/trang tin, chưa phải liên kết bài báo cụ thể. Khi hoàn thiện Backend, cần thay dữ liệu mẫu bằng API và nguồn tin đã xác minh.
