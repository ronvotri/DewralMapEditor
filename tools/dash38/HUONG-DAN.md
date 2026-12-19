# PokeDash → BBTK • địa hình nhiều tầng, bản thử riêng

1. Mở lối tắt **01-PokeDash-sang-BBTK**. Đây là profile PokeDash 10.98 RGB có tích hợp lệnh nhập. Nếu màn hình đen, nhấn **Ctrl + G** và tới X 1057, Y 1032, Z 7.
2. Vào **Chọn → Chế độ chọn → Chọn khoảng tầng**. Ví dụ chọn Z 6 đến Z 8. **Giữ Shift và kéo hình chữ nhật**. Công cụ lấy khung bao toàn bộ các ô được chọn trên mọi tầng trong khoảng, gồm cả vật thể bị che. Không dùng lasso để khoét lỗ.
3. Vào **BBTK → PokeDash → BBTK • sao chép khung chọn nhiều tầng…**. Nút yêu cầu vùng đã chọn và bản nguồn không còn thay đổi chưa lưu. Công cụ đọc file trên đĩa. Chỉ dùng bản sao có sẵn trong Source.
4. Chọn bản thử ban đầu hoặc một kết quả đã lưu, đóng cửa sổ chỉnh sửa kết quả đó trước để tránh thay đổi trong lúc đọc. Xem hình mẫu của từng ID, số sprite phải thêm và danh sách cảnh báo bên dưới. Hình mẫu là khung hình đầu, lớp đầu.
5. Điền tọa độ góc trên trái đích. Z đích tương ứng tầng đầu tiên. Ví dụ chọn từ (1053,1028) tới (1056,1035) trên Z 6–8, đặt ở (30,30,5) thì kết quả nằm ở Z 5–7. Chỉ dùng vị trí trống.
6. Bấm **Tạo và mở bản sao**, xác nhận. Nhấn **Ctrl + G** đến tọa độ đích trong cửa sổ BBTK mới. Xem từng tầng. Lưu ở đây nếu muốn sửa tiếp. Mở lại bằng **Mo-ban-sao.cmd** trong thư mục kết quả. Giữ cả thư mục gồm map, Client, Editor và report.json. Chỉ lấy OTBM sẽ mất liên kết sprite.

## Giới hạn

- Đây là bản địa hình để xem và xây tiếp. Mỗi lần tạo một thư mục riêng trong Results. Chưa đưa vào game hoặc đồng bộ online. Không dùng client mới để chép đè client cũ.
- Dùng đúng cặp DAT/SPR RGB của mapper PokeDash 10.98 và BBTK 8.54. Không dùng bản RGBA của game PokeDash. Hình vốn sai ở nguồn có thể vẫn sai ở đích.
- Ghép sprite theo toàn bộ 32×32 điểm ảnh kèm vùng trong suốt. Dùng lại ID vật thể khi cả hình, bố cục và metadata đã so khớp. Nếu thiếu, thêm sprite và ID vào catalog riêng, không đổi ID cũ. Giới hạn 65.535 sprite của 8.54. Chia vùng giúp thử từng phần, không làm tăng giới hạn tổng.
- Giữ hình học và thứ tự lớp. Không chuyển NPC, spawn, logic server, UID, AID, text, vật trong hộp, quyền sở hữu nhà hay cờ vùng từ nguồn. XML vật thể mới chỉ có tên minh họa. Kiểm tra lại va chạm, cửa, cầu thang, teleport và vật tương tác. Frame động dùng nhịp 8.54.
- Đích đã có ô, vùng quá 100.000 ô, ID thiếu trong catalog nguồn hoặc sai định dạng sẽ chặn thao tác. Khi hủy xác nhận, bản đích giữ nguyên.

## Kiểm tra cục bộ

Cần Python 3.12, Tk và Pillow. Từ thư mục tools/dash38, chạy trên bộ thử riêng, với target là thư mục bản sao chứa poke.otbm và các XML liên quan.

~~~text
python install.py ROOT PORTABLE REFERENCE VIEWER TARGET CLIENT
python test_copy.py ROOT
python -I test_ui.py ROOT
pythonw ROOT/studio.pyw
~~~

PORTABLE là thư mục DME có lệnh nhập. REFERENCE là bộ PokeDash có Client, Editor/data/1098 và map/global_dash.otbm. VIEWER là portable BBTK 8.54 có dữ liệu bbtk854. CLIENT là thư mục catalog BBTK. Hai bài thử dùng vùng mẫu nêu trên và yêu cầu vị trí trống trong bản QA.
