# Sổ tay BBTK Map Studio

[Tải bản PDF](Huong-dan-BBTK-Editor.pdf) · [Tải HTML để tìm kiếm ngoại tuyến](Huong-dan-BBTK-Editor.html)

Trên GitHub, mở tệp rồi chọn nút tải xuống để lưu bản ngoại tuyến. Bản HTML hỗ trợ tìm kiếm không dấu và phóng to hình.

## Mục lục

1. [Mở đúng bản đồ](#m1)
2. [Chuyển Việt ↔ Anh](#m2)
3. [Tìm ô và đổi tầng](#m3)
4. [Dựng một phòng có cửa](#m4)
5. [Tìm vật thể và viết biển báo](#m5)
6. [Thêm Pokémon theo cấp](#m6)
7. [Đặt điểm sinh và NPC](#m7)
8. [Sửa cầu thang và điểm dịch chuyển](#m8)
9. [Đọc ảnh lỗi sau Ctrl+S](#m9)
10. [Rương, UID và nhiệm vụ](#m10)
11. [Mở trình sửa vùng](#m11)
12. [Tô vùng theo hình tự do](#m12)
13. [Vùng bảo vệ và khôi phục](#m13)
14. [Cấm đáp và đấu trường](#m14)
15. [Đưa thay đổi vào game thử](#m15)
16. [Tra nhanh khi gặp lỗi](#m16)

<a id="m1"></a>

## 01 · Mở đúng bản đồ

Các đường dẫn bên dưới dùng bộ cài mẫu trên ổ E. Nếu cài ở nơi khác, thay đường dẫn cho phù hợp. Trước mỗi buổi sửa, xác định bạn đang luyện trên bản sao hay chuẩn bị thay đổi thế giới chính.

### Tập sửa và xem ảnh lỗi ngay sau khi lưu

1. Lưu công việc còn dở và đóng cửa sổ DME cũ. Nếu chưa sẵn sàng đóng, cứ tiếp tục phiên cũ. Trình mở mới sẽ chặn mở trùng.
2. Vào `E:\BBTK-Map-Studio\Zone77`, nhấp đúp **BBTK-Editor-VN4.lnk**. Windows có thể ẩn đuôi .lnk. Để trình mở tự nạp client BBTK 8.54 và bản đồ.
3. Tệp mở mặc định là `Zone77\map\poke.otbm`. Bản này lưu riêng. Sau khi nhấn `Ctrl+S`, chờ thông báo kiểm tra.

> **Muốn làm bản sẽ gửi lên game?** Tại thư mục gốc BBTK-Map-Studio, menu **BBTK-Map-Studio.cmd → 1** mở `Working-World\poke.otbm`. Hai nơi có tệp cùng tên. Sửa tại Zone77 rồi bấm cập nhật ở thư mục gốc không tự chuyển công việc sang Working-World.

### Giữ đường lui

Trước khi sửa lớn, đóng Editor sau khi lưu. Sao chép cả thư mục map sang thư mục có ngày giờ. Giữ bộ `poke.otbm`, `spawn.xml` và `house.xml` cùng phiên bản. Giữ nguyên Baseline, Original-Source và Backups.

![Hình 1 · Hai bản đồ có cùng tên tệp. Kiểm tra thư mục trước khi sửa.](img/01.png)

<a id="m2"></a>

## 02 · Chuyển Việt ↔ Anh

Dùng tiếng Việt để thao tác và chuyển sang English khi đối chiếu tài liệu hoặc cần tìm đúng tên công cụ.

1. Trong tiếng Anh, vào **File → Preferences… → General**. Trong tiếng Việt, vào **Tệp → Cài đặt… → Chung**.
2. Tìm **Language / Ngôn ngữ**. Chọn **Tiếng Việt** hoặc **English**. Giao diện đổi ngay. Đóng cửa sổ cài đặt. Trở lại thanh menu để kiểm tra.
3. Nếu hai bản Editor mở ra khác ngôn ngữ, kiểm tra lối tắt vừa dùng. Mỗi bộ portable có hồ sơ cài đặt riêng.

### Những từ khóa nên giữ nguyên

Tìm **Chansey** bằng tên trong danh mục. Giữ nguyên ID, đường dẫn, tên XML và mã vùng. Chuyển ngôn ngữ giao diện không dịch chữ bạn đã gõ lên biển báo.

> Thông báo tóm tắt dùng tiếng Việt. Khi báo lỗi, giữ cả dòng gốc trong nhật ký tiến trình hoặc tệp JSON để có mã lỗi chính xác. Đừng đổi tên tệp chỉ vì thấy chữ tiếng Anh.

![Hình 2 · Mở Tệp → Cài đặt → Chung rồi chọn Tiếng Việt.](img/02.png)

<a id="m3"></a>

## 03 · Tìm ô và đổi tầng

Mỗi điểm có ba số X, Y, Z. Cùng X và Y nhưng khác Z là hai ô độc lập.

| Thao tác | Phím mặc định | Cách dùng |
| --- | --- | --- |
| Đến tọa độ | Ctrl+G | Nhập X, Y, Z rồi xác nhận. Nhấn P để về vị trí trước. |
| Lên / xuống | + hoặc = / − | Z7 là mặt đất, Z6 lên một tầng, Z8 xuống một tầng. |
| Thu phóng | Ctrl++ / Ctrl+− | Ctrl+0 đưa về mức chuẩn. |
| Định hướng | M / Shift+G | Bản đồ nhỏ / lưới ô. |
| Nhìn xuyên tầng | Ctrl+W | Bật hoặc tắt lớp tầng dưới trước khi kết luận một ô có nền. |
| Kiểm tra đường | O / Y | Hiện đường đi / chú thích khi rê chuột. |

### Bài thử trong một phút

Nhấn Ctrl+G, nhập **1502, 1002, 5**. Bật lưới. Nhấn dấu trừ một lần để xem Z6 ở cùng vị trí. Đối chiếu hai tầng rồi nhấn dấu bằng để trở lại Z5. Nếu phím nhập thành chữ, bấm ra khỏi ô nhập trước.

![Hình 3 · Từ mặt đất, tăng độ cao sẽ giảm số Z.](img/03.png)

<a id="m4"></a>

## 04 · Dựng một phòng có cửa

Bắt đầu bằng phòng nhỏ trên bản sao. Làm xong đường đi trước khi trang trí.

1. **Khoanh vị trí.** Bật lưới bằng Shift+G. Chọn tầng hiện tại trong menu vùng chọn để tránh sửa luôn tầng khuất. Chọn một vùng trống cỡ 7 × 7 ô.
2. **Tô nền.** Chọn bảng **Địa hình**, chọn nền và cọ nhỏ. Tô thử một ô, kiểm tra đúng mẫu rồi kéo lấp nền. Dùng Ctrl+Z nếu cọ vẽ rộng hơn dự kiến.
3. **Dựng tường.** Chọn cọ tường, đi dọc mép phòng, chừa một lối ra. Chọn cọ cửa hợp kiểu tường. Để ít nhất một ô đi được ở hai phía cửa.
4. **Kiểm đường.** Bật O. Kiểm tra lối từ bên ngoài vào giữa phòng. Nếu bị chặn, xem từng vật thể xếp chồng, đặc biệt đá, tủ, quầy và viền.
5. **Đặt đồ.** Dùng bảng Trang trí cho cụm có sẵn, Vật phẩm gốc (RAW) khi cần đúng ID. Đừng dùng hình trang trí thay nền chịu bước chân.
6. **Hoàn thiện.** Nếu cần mái, lên tầng rồi dựng mái đúng vị trí. Tắt lớp tầng dưới để xem có chỗ thủng. Lưu và mở lại bản sao để kiểm tra.

### Sao chép một căn nhà có sẵn

Chọn đúng phạm vi tầng. Dùng Ctrl+C, Ctrl+V, căn điểm đặt rồi xác nhận trên ô đích. Kiểm tra từng tầng, rương, điểm dịch chuyển và NPC. Dùng Ctrl+X khi muốn di chuyển. Ctrl+Z hoàn tác, Ctrl+Shift+Z làm lại.

> **Phòng xây bằng gạch và nhà có chủ là hai việc riêng.** Nếu cần nhà có mã quản lý, xem lớp nhà bằng Ctrl+H và kiểm tra dữ liệu nhà đi kèm. Chỉ dựng tường chưa tạo quyền sở hữu.

### Nhìn thử như người chơi

Ctrl+Shift+I mở mô phỏng trong Editor. Quan sát cửa, mái, vật cản và góc khuất. Bấm Shift+L để so sánh ánh sáng. Kiểm tra logic cầu thang và tương tác NPC thêm trong game Local.

<a id="m5"></a>

## 05 · Tìm vật thể và viết biển báo

Phân biệt mã vật thể trên máy chủ với mã hình trên client. Dùng Server ID khi nhập mã biển.

1. Nhấn `Ctrl+F` để tìm vật thể. Tìm theo ID hoặc tên `sign`. Dùng Ctrl+J khi muốn nhảy đến vật thể. Nếu có nhiều kết quả, đối chiếu X/Y/Z.
2. Chọn biển và đặt thử ở mép đường có ô đứng cạnh. Mở menu chuột phải trên biển rồi chọn **Thuộc tính**. Nếu ô có nhiều lớp, kiểm tra đúng ID trước khi sửa.
3. Với **1434** (hình 2017) hoặc **1429** (hình 2012), nhập nội dung ở ô **Nội dung / Text**. Với đồ trang trí được hỗ trợ, bật **Cho phép đọc chữ** khi cần. Trường mô tả được lưu riêng.

> ĐẢO HÓA THẠCH!!!<br>Cẩn thận, tại đây có nhiều Pokémon rất mạnh và hung dữ!

4. Đọc lại trong **Xem trước Unicode BBTK**. Nếu bản xem trước Tibia 7.72 thiếu dấu, so sánh với ô nhập và bản Unicode. Không sửa thành chữ không dấu chỉ vì phông cũ.
5. Muốn đổi hình, dùng **Đổi sang ID biển báo** với mẫu hợp lệ. Xem lại hướng biển và nội dung. Xoay bố cục vùng chọn có thể giữ nguyên hướng hình.
6. Đồng ý, lưu, mở lại và kiểm tra chữ. Nhân đôi biển, sửa chữ bản thứ hai, bảo đảm biển đầu vẫn còn nguyên. Biển thường không cần UID hay AID.

> **Trong game thử**, đứng cạnh từng biển, tương tác rồi xem nhật ký. Nếu không thấy, kiểm đúng bản đồ vừa dựng, ô đứng và trường Text. Công cụ kiểm tra sau lưu không chứng nhận tương tác trong game.

### Thay hàng loạt

Ctrl+Shift+F mở công cụ thay vật thể. Tập trên một vùng nhỏ, kiểm tra số lượng trước khi áp dụng. Tránh thay toàn bản đồ với biển có chữ, vật thể nhiệm vụ hay thang chỉ vì trông giống nhau.

<a id="m6"></a>

## 06 · Thêm Pokémon theo cấp

Ví dụ bạn muốn đặt Chansey ở cấp 20 hoặc trong khoảng 20–25. Kiểm tra danh mục trước để tránh tạo trùng.

1. Mở **Bản đồ → Sửa quái** (Map → Edit Monsters). Đây là cửa sổ **Quản lý quái và NPC**. Nếu mục bị mờ, kiểm tra đã nạp client BBTK.
2. Chọn quái có sẵn. Tìm Chansey và kiểm tra đúng hình. Nếu đã có biến thể phù hợp, dùng thẳng biến thể đó.
3. Nếu cần tạo mẫu trong bảng cọ, chọn loài gốc. Bỏ chọn NPC. Đặt **Cấp biến thể** từ 20 đến 25. Muốn cấp cố định, đặt cả hai bằng 20.
4. Bấm **Biến thể cấp**. Kiểm tra tên nháp `Chansey 20-25` hoặc `Chansey 20`. Chỉ lưu khi đúng tên và đúng mẫu. Tránh sửa đè tên gốc.
5. Quay lại bảng cọ **Sinh vật** để tìm mẫu vừa lưu. Thiết lập điểm sinh trước khi đặt vào bản đồ.

> **Lưu mẫu chỉ thêm vào danh mục Editor.** Thao tác này không tạo XML, AI, bộ chiêu hay thông số máy chủ. Chỉ dùng loài và cấp được bộ nguồn hỗ trợ. Nếu cập nhật báo thiếu định nghĩa, chọn mẫu có sẵn đã được nhận diện rồi kiểm tra lại.

![Hình 6 · Cửa sổ kiểm thử Qt. Nhập hai ô Cấp biến thể bên phải rồi bấm Biến thể cấp ở góc dưới trái. Thông số ngoại hình chỉ để minh họa.](img/06.png)

<a id="m7"></a>

## 07 · Đặt điểm sinh và NPC

Một điểm sinh quản lý một vùng. Vị trí cụ thể của từng Pokémon nằm bên trong vùng đó.

### Ví dụ đặt một Chansey cạnh lối vào

1. Về đúng tầng. Bật `S` để nhìn điểm sinh, `F` để nhìn sinh vật và `O` để kiểm tra đường đi. Tắt Ctrl+W nếu tầng dưới làm bạn nhầm nền.
2. Trong bảng Sinh vật, chọn cọ **Điểm sinh**. Chọn bán kính nhỏ vừa đủ bao trùm chỗ đặt. Bấm ô trung tâm. Nếu đã có điểm sinh phù hợp, dùng lại.
3. Vùng có nhiều điểm sinh chồng nhau? Nhấp phải điểm mong muốn, chọn **Dùng làm điểm sinh gốc**. Xong việc, chọn **Chọn điểm sinh tự động** để bỏ ghim.
4. Chọn mẫu Pokémon, đặt vào ô có nền đi được trong vùng, tránh đúng ô thang, cổng, cửa và chỗ đứng nói chuyện với NPC.
5. Mở thuộc tính sinh vật để kiểm tra tên, thời gian tái sinh và điểm sinh. Lưu, đóng và mở lại bản sao. Kiểm tra cả `spawn.xml` cùng thư mục.

### Di chuyển cả nhóm

Nhấp phải vào điểm sinh. Chọn **Di chuyển điểm sinh và Pokémon** nếu muốn mang theo cả nhóm. Chọn **Di chuyển điểm sinh** khi chỉ dời tâm và kiểm lại từng con sau đó. Nhân đôi cả nhóm sẽ tăng số lượng quái.

### Đặt NPC bán hàng hoặc hồi phục

[Build 38 · Tự tạo nhiệm vụ, phần thưởng, cửa hàng và đội hình trong thuộc tính NPC](https://github.com/ronvotri/BBTK/blob/development/build38-world-studio/docs/NPC38-VI.md)

Chọn NPC có sẵn theo tên rồi đặt đúng tầng. Để một lối đi tới vị trí tương tác trước quầy. Trong game thử, đi từ cửa vào, nói chuyện, thoát hộp thoại rồi thử lần hai. Hình NPC xuất hiện chưa chứng minh cửa hàng hoặc nhiệm vụ đã hoạt động.

> **Không thấy quái?** Kiểm tra F, S, Z, bộ lọc tìm kiếm và tệp điểm sinh đi kèm. Đừng đặt thêm nhiều con khi lớp hiển thị đang tắt.

<a id="m8"></a>

## 08 · Sửa cầu thang và điểm dịch chuyển

Thang có hai đầu. Hình bậc thang ở tầng nguồn chưa bảo đảm ô bước ra ở tầng đích có nền đi được.

1. **Xác định kiểu.** Thang tự chuyển tầng kích hoạt khi bước lên. Thang Other cần tương tác. Điểm dịch chuyển dùng tọa độ trong thuộc tính **Điểm đến**.
2. **So hai tầng.** Nhấn Ctrl+S. Trong báo cáo, bấm lần lượt tọa độ **Từ** và **Đích dự kiến**. Tắt lớp tầng dưới, bật O và Shift+G. Nhìn cả chỗ đứng lẫn lối ra phía trước.
3. **Sửa trên bản sao.** Nếu muốn có lối đi, đặt nền phù hợp ở tầng đích, dọn vật cản trên lối ra rồi thử đường về. Nếu bậc chỉ để trang trí, chọn mẫu không có chức năng đổi tầng.
4. **Kiểm tra lại.** Đối với cổng, mở thuộc tính và kiểm đủ X, Y, Z sau khi dán. Không đặt cổng và thang cùng một ô. Lưu rồi đi hai chiều trong game thử.

> Bản sao kiểm tra ngày 13/12/2026 còn 4 vị trí nguồn ở **X1502, Y1002–1005, Z5**. Hãy theo báo cáo mới sau mỗi lần lưu. Kiểm tra đường đi mong muốn trước khi sửa.

![Hình 8 · Sơ đồ minh họa cách đối chiếu bốn ô giữa hai tầng. Kiểm tra hướng ra thực tế trước khi đặt nền.](img/08.png)

<a id="m9"></a>

## 09 · Đọc ảnh lỗi sau Ctrl+S

Dùng lối tắt VN4. Mỗi lần lưu, chờ quét xong trước khi kết luận. Không cần chạy thêm cửa sổ lệnh cho bước này.

| Thông báo | Cách xử lý tại chỗ |
| --- | --- |
| Cần nền đi được | Bấm tọa độ đích. Kiểm tra nền, tầng và vật cản. ID được liệt kê là vật thể ở ô thứ hai. |
| Trùng UID | Mở cả Ô 1 và Ô 2. Xác định rương nhiệm vụ phải giữ mã. Không xóa ID theo thứ tự hiển thị. |
| Hai điểm dịch chuyển | Xem từng lớp vật thể trong ô, giữ đúng một đích theo thiết kế. |
| Bản đồ đã thay đổi | Chờ ghi tệp xong. Lưu lại để nhận báo cáo đúng phiên bản. |
| Không dựng được ảnh | Dùng Ctrl+G với tọa độ. Kiểm tra hồ sơ client nếu nhiều ảnh cùng mất. |

Ảnh minh họa có cho tối đa 24 lỗi đầu. Cảnh báo cũ là những trường hợp có sẵn theo phép đối chiếu. Kết quả sạch ở đây chỉ bao phủ các mục được quét. Vẫn cần kiểm tra sinh vật, nhiệm vụ và đường đi khi dựng game.

![Hình 9 · Bấm từng tọa độ trong báo cáo để so sánh hai đầu cầu thang.](img/09.png)

<a id="m10"></a>

## 10 · Rương, UID và nhiệm vụ

Server ID quyết định mẫu vật thể. UID xác định một đối tượng cụ thể. AID dùng cho hành động được mã game xử lý.

### Dời rương nhiệm vụ đang hoạt động

1. Ghi tọa độ cũ, mã vật thể, UID, AID và nội dung thuộc tính. Chụp lại trước khi di chuyển.
2. Trên bản sao, chọn đúng rương. Dùng cắt và dán thay vì để hai rương cùng UID. Đặt nơi người chơi có thể tiếp cận.
3. Kiểm tra mã ở chỗ mới và kiểm tra chỗ cũ đã hết rương đó. Lưu rồi đọc báo cáo. Khi thử, kiểm tra người chưa đủ điều kiện, đủ điều kiện và người đã nhận thưởng.

| Rương đã có xử lý | UID | Rương đã có xử lý | UID |
| --- | --- | --- | --- |
| Pewter | 55000 | Desert | 55001 |
| Ice | 55002 | Venom | 55003 |
| Valley | 50004 | Tàu đắm | 50013 |

> Đây là các mã tham chiếu của bộ Studio hiện tại. Không gán chúng cho rương mới để tạo thưởng. Không dùng UID 1000 để suy ra phần thưởng khi thiếu dữ liệu. Một số cửa hoặc script còn phụ thuộc tọa độ cố định.

### Soạn nhiệm vụ thử

Trong công cụ tạo nhiệm vụ, chọn OTBM đã lưu và nạp lại dữ liệu bản đồ. Chọn NPC có vị trí xác minh được, thêm từng mục tiêu và phần thưởng. Gộp ID thu thập trùng nhau. Nếu có trùm, thêm ít nhất một đối thủ.

Duyệt bản nháp, đọc các mục thiếu điểm neo rồi sửa. Thay đổi biểu mẫu buộc phải duyệt lại. Lưu gói JSON vào thư mục thử riêng. Việc xuất gói chưa kích hoạt nhiệm vụ. Kiểm tra đường đi từ NPC đến mục tiêu rồi quay về nhận thưởng.

<a id="m11"></a>

## 11 · Mở trình sửa vùng

Dùng bản đồ đích đã lưu. Cọ vùng làm việc với tệp trên đĩa, nên thay đổi còn nằm trong cửa sổ đang mở sẽ chưa xuất hiện.

1. Lưu bản sao. Mở **BBTK → Quản lý nguồn / Quét vùng…**. Đặt kho mã tin cậy là `E:\BBTK-Map-Studio\Zone77\BBTK`. Nếu cần chọn Python, dùng `python.exe` của Python 3.12.
2. Hồ sơ đích là `Zone77\profile854.json`. Trong phần đích, chọn bản sao OTBM đã lưu. Kéo xuống **Mở trình sửa vùng**. Nếu nút bị mờ, kiểm tra đường dẫn đích và đợi công cụ hết bận.
3. Chọn **Xem cờ gốc**. Nhập X1, Y1, X2, Y2 cho hình chữ nhật. Chọn đúng tầng, bấm **Kiểm tra vùng**. Có thể chọn cả Z5 và Z7 mà bỏ qua Z6.
4. Muốn nhìn địa hình, chọn **Mở bản đồ đích / kéo khung**. Nhập vị trí, chọn Z và kích thước cửa sổ từ 16 × 16 tới 64 × 64. Làm mới, kéo chọn rồi kiểm lại tổng số ô.

> **Khi chỉ sửa vùng**, dùng bản đồ đích. Phần nguồn phục vụ quét và sao chép từ bản đồ khác. Không dùng thư mục bản đồ đang làm làm nơi xuất bản thử.

![Hình 11 · Chọn hồ sơ đích và bản đồ đã lưu trước khi mở trình sửa vùng.](img/11.png)

<a id="m12"></a>

## 12 · Tô vùng theo hình tự do

Ví dụ khoanh sân chữ L nhưng chừa lối ra. Dùng cọ thay vì lấy cả hình chữ nhật bao ngoài.

1. Trong ảnh đích, bật **Cọ vùng**. Chọn 5 × 5 cho khoảng rộng, 3 × 3 cho đường giữa, 1 × 1 để sửa sát mép.
2. Giữ chuột trái và kéo một nét ngắn. Thả ra, xem số ô đã tô. Bật **Tẩy** và kéo qua phần chừa trống. Tắt Tẩy trước khi tô thêm.
3. **Hoàn tác nét** lùi một nét. **Xóa nét** bỏ phần đã tô. Muốn chuyển phương pháp, bấm **Bỏ nét cọ / về khung chữ nhật**.
4. Đổi tầng trên ảnh khi cần. Kiểm tra từng tầng và số ô đã chọn. Nhấn **Dùng ô đã tô**, sau đó chọn loại vùng, mã vùng và duyệt lại.

> Giới hạn gồm 512 đoạn ô liên tiếp và 65.536 ô trong khung bao. Nhiều nét rời, cách xa nhau có thể vượt giới hạn dù số ô màu thấp. Chia thành các vùng nhỏ, mã riêng và kiểm lại khe hở.

![Hình 12 · Các ô xanh là vùng được chọn. Tẩy bớt để chừa lối ra.](img/12.png)

<a id="m13"></a>

## 13 · Vùng bảo vệ và khôi phục

Protection Zone (PZ) là cờ trên ô của bản đồ. Dùng quy trình này để tạo bản sao kiểm chứng trước khi dùng thật.

1. Chọn **Vùng bảo vệ**, chọn thêm hoặc gỡ. Nhập mã như `tram-hoi-phuc-01`. Dùng chữ thường a–z, số và dấu gạch nối. Bắt đầu bằng chữ hoặc số, tối đa 48 ký tự.
2. Bấm **Duyệt vùng**. Xem số lượng ô, tầng và sơ đồ. Xanh lá là PZ, xanh dương là gỡ PZ, đỏ là bị chặn hoặc chưa biết, màu tối là khoảng trống. Đổi đầu vào thì duyệt lại.
3. Chọn thư mục thử riêng có sẵn, tách khỏi cả kho mã và bản đồ. Xác nhận chỉ áp dụng trên bản sao rồi bấm **Áp dụng lên bản sao**. Nếu không có ô thay đổi hoặc có lỗi chặn, nút có thể bị khóa.
4. Ghi lại đường dẫn bản sao lưu và bản thử. Muốn thử hoàn nguyên, ngay trong phiên này, chọn xác nhận rồi **Khôi phục bản sao lưu**. Công cụ tạo thêm một bản riêng.

> Khôi phục dùng giao dịch PZ đã xác minh gần nhất trong phiên. Chạy phân tích khác có thể làm mất tham chiếu ấy. Giữ lại cả thư mục kết quả. So sánh SHA-256 giữa bản sao lưu và bản khôi phục nếu cần chứng minh giống hệt.

![Hình 13 · Giữ cả bản sao lưu và bản thử để có thể đối chiếu sau khi khôi phục.](img/13.png)

<a id="m14"></a>

## 14 · Cấm đáp và đấu trường

Hai loại này dùng thư viện vùng JSON riêng. Lưu bản đồ OTBM không tự bật chúng trong game.

1. Chọn **Cấm đáp** hoặc **Đấu trường**, đặt mã riêng rồi **Duyệt vùng**. Không để đấu trường đè vùng bảo vệ có sẵn.
2. Mở **Thư viện vùng đã duyệt**. Để trống khi tạo mới, hoặc chọn JSON cũ và bấm **Kiểm tra thư viện**. Xem đúng bản đồ rồi xác nhận và bấm **Thêm vùng đã duyệt**.
3. Chọn thư mục thử và **Lưu thư viện JSON mới**. Muốn thêm vùng tiếp theo, nạp lại bản mới nhất. Khi xóa, lấy đúng mã đầy đủ hiển thị trong danh sách, kể cả tiền tố nếu có.
4. Kiểm tra lại thư viện cùng bản xuất thế giới trùng khớp. Chọn **Xuất thử cấm đáp** hoặc **Xuất thử vùng và đấu trường** rồi lưu gói thử JSON riêng.

**Thử trong game riêng.** Bay qua vùng rồi đáp ở ô đã tô, ô chừa trống và cùng tọa độ ở tầng khác. Vùng cấm đáp chỉ ngăn kết thúc bay tại ô thuộc vùng. Với đấu trường, kiểm tra lời mời đấu tập NPC đúng ranh giới. Đối chiếu HP, vật phẩm và bản lưu trước và sau khi thoát. Gói thử chưa bật PvP.

![Hình 14 · Ô tím thuộc vùng cấm đáp. Khi thử ô trống và tầng khác, hãy chọn vị trí có nền hợp lệ.](img/14.png)

<a id="m15"></a>

## 15 · Đưa thay đổi vào game thử

Trước tiên xác nhận bản nào chứa công việc mới nhất. Việc thấy thay đổi trong Editor chưa cho biết game nào đã nhận bản đó.

### Nếu bạn sửa trên Zone77

1. Lưu và đóng Editor. Giữ bản sao riêng cho cả **Zone77\map** và **Working-World**. Ghi lại thời điểm, tọa độ và loại thay đổi.
2. Nếu Working-World cũng đã được sửa riêng, đừng chép đè. Mở từng bản riêng, đối chiếu rồi làm lại phần cần giữ trên đúng bản làm việc. Đặc biệt kiểm tra thay đổi NPC, nhà và rương.
3. Chỉ khi chắc chắn muốn dùng trọn bản sao thay cho bản làm việc mới chuyển cả bộ OTBM và XML phù hợp. Giữ bản cũ, kiểm tra tên tệp tham chiếu và mở lại qua menu chính trước khi cập nhật. Không đưa tệp QA-COPY vào bản chính.

### Khi đã sửa đúng Working-World

1. Trong `E:\BBTK-Map-Studio`, mở **BBTK-Map-Studio.cmd**. Mục 1 mở Editor của quy trình chính. Xác nhận một điểm mốc vừa sửa rồi lưu.
2. Mục 2 **Cập nhật Local** dùng để sao lưu, kiểm tra và dựng bản trên máy. Trong lúc chạy, ngừng sửa và lưu. Khi đạt, mở `Mo-Game-Thu.cmd` và đi đến điểm mốc.
3. Mục 3 **Cập nhật Online** gửi lên nhánh thử và chờ CI. Chỉ dùng khi thực sự muốn gửi. Kiểm thử đường đi và dữ liệu trên bản thử trước khi quyết định phát hành.

> **Đọc trạng thái.** FAIL hoặc BLOCKED nghĩa là dừng để xem lỗi. WAITING_CI là đang chờ. PASS chỉ xác nhận bước vừa chạy. Chỉ nhập `PHAT HANH` nếu chủ động muốn cập nhật link chính, rồi kiểm tra kết quả sau khi hoàn tất.

Luồng trên là của bộ Studio chính. Tạo bản thử trong trình quản lý vùng, sao chép JSON hoặc nhấn Ctrl+S trong VN4 đều không tự công bố thay đổi.

<a id="m16"></a>

## 16 · Tra nhanh khi gặp lỗi

Nếu không chắc một thao tác có ghi dữ liệu hay không, thực hiện lần đầu trong bản sao riêng và kiểm tra lại sau khi mở tệp.

| Hiện tượng | Kiểm tra theo thứ tự |
| --- | --- |
| Editor báo đang mở | Kiểm tra các cửa sổ DME và lưu phần đang làm. Đóng bình thường rồi mở VN4. Không ép tắt khi còn thay đổi chưa lưu. |
| Màn đen, sai hình | Kiểm tra lối tắt và hồ sơ BBTK 8.54, cặp Tibia.dat và Tibia.spr trong Client. Không trộn client khác hoặc tự thay danh mục. |
| Tô sai tầng | Hoàn tác. Xem Z, tắt tầng dưới và chọn tầng hiện tại. Thử một ô trước khi kéo cả mảng. |
| Không thấy kiểm tra sau lưu | Kiểm tra đang mở bằng VN4, tệp đã thực sự lưu và tiến trình đã xong. Mở DME.exe trực tiếp có thể thiếu cấu hình bộ kiểm tra. |
| Có ảnh thang nhưng không đi được | Nhìn ID và chức năng đổi tầng, nền đích, hướng bước ra và vật cản. Thử cả chiều đi và chiều về. |
| Không lưu được thư viện | Chọn lại đúng OTBM đã lưu, kiểm tra JSON gần nhất, duyệt lại nét cọ, xác nhận thao tác và chọn thư mục thử riêng còn trống. |
| Game vẫn là map cũ | So sánh Zone77 với Working-World, kiểm tra bước Local có PASS không, kiểm tra đúng link thử hay link chính và đúng Z. |

### Trước khi kết thúc buổi sửa

- Ghi lại tên tệp, tọa độ X/Y/Z, ID vật thể, mã vùng và mục đích thay đổi.
- Lưu, đợi báo cáo, chụp màn hình nếu có lỗi. Mở lại để kiểm tra đúng phiên bản.
- Kiểm tra đường tới và về, lối đứng tương tác, điểm sinh, chữ tiếng Việt và các vùng có khoảng trống.
- Giữ bản sao trước và sau. Chỉ chuyển sang bản chính sau khi đối chiếu.

Soạn cho BBTK Map Studio · Editor a81ee13 · 13/12/2026. Hình 6 dùng giao diện kiểm thử Qt. Các hình còn lại là sơ đồ minh họa thao tác. Tên, tọa độ và số lỗi trong ảnh có thể khác phiên hiện tại.
