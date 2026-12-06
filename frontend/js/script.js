/* NewsTok MVP - Vanilla JavaScript */

const newsData = [
  {id:1,category:"Công nghệ",title:"Trí tuệ nhân tạo đang thay đổi cách con người làm việc",summary:"AI đang dần trở thành cộng sự trong văn phòng, nhà máy và trường học. Từ tự động hóa công việc lặp lại đến hỗ trợ phân tích dữ liệu, công nghệ này mở ra cơ hội tăng năng suất nhưng cũng đặt ra yêu cầu mới về kỹ năng và trách nhiệm của người lao động.",source:"Tech News",time:"2 giờ trước",readingTime:"3 phút đọc",image:"https://images.unsplash.com/photo-1677442136019-21780ecad995?w=1200",url:"https://www.technologyreview.com/"},
  {id:2,category:"Kinh tế",title:"Thương mại điện tử tiếp tục định hình thị trường bán lẻ",summary:"Mua sắm trực tuyến ngày càng gắn với video ngắn, đề xuất cá nhân hóa và thanh toán số. Các nhà bán lẻ phải đầu tư vào trải nghiệm giao hàng, dịch vụ hậu mãi và niềm tin của khách hàng để cạnh tranh trong thị trường đang thay đổi nhanh chóng.",source:"Economic Daily",time:"3 giờ trước",readingTime:"2 phút đọc",image:"https://images.unsplash.com/photo-1556740738-b6a63e27c4df?w=1200",url:"https://www.reuters.com/"},
  {id:3,category:"Thế giới",title:"Các thành phố thúc đẩy giao thông xanh và bền vững",summary:"Nhiều đô thị đang ưu tiên phương tiện công cộng, làn đường dành cho xe đạp và xe điện nhằm giảm khí thải. Chuyển đổi giao thông cần đi cùng quy hoạch dài hạn, hạ tầng thuận tiện và khả năng tiếp cận bình đẳng cho người dân.",source:"World News",time:"5 giờ trước",readingTime:"3 phút đọc",image:"https://images.unsplash.com/photo-1519501025264-65ba15a82390?w=1200",url:"https://www.un.org/"},
  {id:4,category:"Khoa học",title:"Kính thiên văn mở rộng hiểu biết về những thế giới xa xôi",summary:"Các quan sát thiên văn thế hệ mới giúp giới khoa học nghiên cứu khí quyển của những hành tinh ngoài hệ Mặt Trời. Dữ liệu này chưa đưa ra câu trả lời cuối cùng về sự sống ngoài Trái Đất, nhưng giúp thu hẹp những nơi cần được khảo sát sâu hơn.",source:"Science Today",time:"6 giờ trước",readingTime:"4 phút đọc",image:"https://images.unsplash.com/photo-1446776811953-b23d57bd21aa?w=1200",url:"https://science.nasa.gov/"},
  {id:5,category:"Công nghệ",title:"Những xu hướng công nghệ đáng chú ý trong năm nay",summary:"AI tạo sinh, điện toán đám mây và tự động hóa tiếp tục là những lĩnh vực được doanh nghiệp quan tâm. Thách thức không chỉ nằm ở việc áp dụng công nghệ mới mà còn ở bảo mật dữ liệu, chi phí vận hành và đào tạo nhân lực.",source:"Tech News",time:"8 giờ trước",readingTime:"3 phút đọc",image:"https://images.unsplash.com/photo-1518770660439-4636190af475?w=1200",url:"https://www.wired.com/"},
  {id:6,category:"Kinh tế",title:"Thanh toán không tiền mặt trở thành thói quen tiêu dùng",summary:"Ví điện tử, ngân hàng số và mã QR giúp giao dịch nhanh chóng hơn tại cửa hàng lẫn trên nền tảng trực tuyến. Cùng với tiện ích là nhu cầu bảo vệ thông tin cá nhân, xác thực giao dịch và nâng cao nhận thức về lừa đảo số.",source:"Economic Daily",time:"1 ngày trước",readingTime:"2 phút đọc",image:"https://images.unsplash.com/photo-1556742049-0cfed4f6a45d?w=1200",url:"https://www.worldbank.org/"}
];

const $ = (selector) => document.querySelector(selector);
const newsGrid = $("#newsGrid");
const feedContainer = $("#feedContainer");
const categoryList = $("#categoryList");
const searchInput = $("#searchInput");
const clearSearch = $("#clearSearch");
const emptyMessage = $("#emptyMessage");
const feedEmptyMessage = $("#feedEmptyMessage");
const newsSection = $("#discover");
const feedView = $("#feedView");
const articleDialog = $("#articleDialog");
const summaryDialog = $("#summaryDialog");
const commentsDialog = $("#commentsDialog");
const dialogContent = $("#dialogContent");
const toast = $("#toast");

let currentCategory = "Tất cả";
let searchKeyword = "";
let toastTimer;
let activeCommentNewsId = null;

function readComments() {
  try {
    const stored = JSON.parse(localStorage.getItem("newstok-comments") || "{}");
    return stored && typeof stored === "object" && !Array.isArray(stored) ? stored : {};
  } catch { return {}; }
}
let commentsByNews = readComments();

function persistComments() {
  try { localStorage.setItem("newstok-comments", JSON.stringify(commentsByNews)); }
  catch { showToast("Không thể lưu bình luận trên trình duyệt này."); }
}

function getCommentsCount(id) {
  return Array.isArray(commentsByNews[id]) ? commentsByNews[id].length : 0;
}

function readStoredSet(key) {
  try {
    const values = JSON.parse(localStorage.getItem(key) || "[]");
    return new Set(Array.isArray(values) ? values.map(Number) : []);
  } catch {
    return new Set();
  }
}
const likedNews = readStoredSet("newstok-liked");
const savedNews = readStoredSet("newstok-saved");

function persistSet(key, values) {
  try { localStorage.setItem(key, JSON.stringify([...values])); }
  catch { showToast("Trình duyệt không thể lưu trạng thái lúc này."); }
}

function escapeHTML(value) {
  return String(value).replace(/[&<>"']/g, (char) => ({"&":"&amp;","<":"&lt;",">":"&gt;",'"':"&quot;","'":"&#39;"}[char]));
}

function getFilteredNews() {
  const keyword = searchKeyword.toLocaleLowerCase("vi");
  return newsData.filter((news) => {
    const categoryMatch = currentCategory === "Tất cả" || news.category === currentCategory || (currentCategory === "__saved" && savedNews.has(news.id));
    const searchable = `${news.title} ${news.summary} ${news.source} ${news.category}`.toLocaleLowerCase("vi");
    return categoryMatch && searchable.includes(keyword);
  });
}

function actionButton(news, action, inFeed = false) {
  const active = action === "like" ? likedNews.has(news.id) : savedNews.has(news.id);
  const label = action === "like" ? (active ? "Bỏ thích" : "Thích bài viết") : (active ? "Bỏ lưu" : "Lưu bài viết");
  const icon = action === "like" ? (active ? "♥" : "♡") : (active ? "▣" : "♧");
  return `<button class="icon-button ${active ? "active" : ""}" type="button" data-action="${action}" data-id="${news.id}" aria-label="${label}" aria-pressed="${active}">${icon}</button>`;
}

function renderNews() {
  const items = getFilteredNews();
  newsGrid.innerHTML = items.map((news, index) => `
    <article class="news-card">
      <div class="card-image-wrap">
        <img class="news-image" src="${escapeHTML(news.image)}" alt="${escapeHTML(news.title)}" loading="lazy" onerror="this.style.opacity='.25'">
        <span class="image-shade"></span><span class="card-index">0${index + 1} / STORY</span>
      </div>
      <div class="card-body">
        <div class="card-top"><span class="news-category">${escapeHTML(news.category)}</span><span class="reading-time">◷ ${escapeHTML(news.readingTime)}</span></div>
        <h3 class="news-title">${escapeHTML(news.title)}</h3>
        <p class="news-summary">${escapeHTML(news.summary)}</p>
        <div class="card-footer"><span class="source-meta">${escapeHTML(news.source)} · ${escapeHTML(news.time)}</span><div class="card-actions">${actionButton(news,"like")}${actionButton(news,"save")}</div><button class="read-link" type="button" data-action="detail" data-id="${news.id}">Đọc thêm ↗</button></div>
      </div>
    </article>`).join("");
  emptyMessage.hidden = items.length !== 0;
  $("#resultsLabel").textContent = `ĐANG HIỂN THỊ ${String(items.length).padStart(2,"0")} CÂU CHUYỆN`;
  $("#allCount").textContent = String(newsData.length).padStart(2,"0");
  clearSearch.hidden = searchInput.value.length === 0;
}

function renderFeed() {
  const items = getFilteredNews();
  feedContainer.innerHTML = items.map((news, index) => `
    <article class="feed-item">
      <img src="${escapeHTML(news.image)}" alt="${escapeHTML(news.title)}" loading="lazy">
      <div class="feed-overlay"></div>
      <div class="feed-content">
        <span class="news-category">${escapeHTML(news.category)} · STORY 0${index + 1}</span>
        <h3>${escapeHTML(news.title)}</h3><p>${escapeHTML(news.summary)}</p>
        <div class="feed-info"><span>${escapeHTML(news.source)} · ${escapeHTML(news.time)}</span><div class="feed-actions">${actionButton(news,"like",true)}${actionButton(news,"save",true)}<button class="feed-detail-button" type="button" data-action="detail" data-id="${news.id}">Đọc chi tiết ↗</button><button class="feed-comment-button" type="button" data-action="comments" data-id="${news.id}">▤ Bình luận (${getCommentsCount(news.id)})</button><button class="feed-summary-button" type="button" data-action="summary" data-id="${news.id}">✦ Tóm tắt bài báo</button></div></div>
      </div>
    </article>`).join("");
  feedEmptyMessage.hidden = items.length !== 0;
  feedContainer.hidden = items.length === 0;
}

function renderAll() {
  renderNews();
  if (!feedView.hidden) renderFeed();
}

function setCategory(category) {
  currentCategory = category;
  categoryList.querySelectorAll(".category").forEach((button) => {
    const active = button.dataset.category === category;
    button.classList.toggle("active", active);
    button.setAttribute("aria-pressed", String(active));
  });
  renderAll();
}

function showToast(message) {
  toast.textContent = message;
  toast.classList.add("show");
  clearTimeout(toastTimer);
  toastTimer = setTimeout(() => toast.classList.remove("show"), 2100);
}

function toggleAction(id, action) {
  const targetSet = action === "like" ? likedNews : savedNews;
  const wasActive = targetSet.has(id);
  if (wasActive) targetSet.delete(id); else targetSet.add(id);
  persistSet(action === "like" ? "newstok-liked" : "newstok-saved", targetSet);
  renderAll();
  if (action === "save") showToast(wasActive ? "Đã xóa khỏi danh sách đã lưu." : "Đã lưu bài viết để đọc sau.");
  else showToast(wasActive ? "Đã bỏ thích bài viết." : "Bạn đã thích bài viết này.");
}

function openArticle(id) {
  const news = newsData.find((item) => item.id === id);
  if (!news) return;
  dialogContent.innerHTML = `
    <img class="dialog-image" src="${escapeHTML(news.image)}" alt="${escapeHTML(news.title)}">
    <div class="dialog-body">
      <span class="news-category">${escapeHTML(news.category)}</span>
      <h2 id="dialogTitle">${escapeHTML(news.title)}</h2>
      <div class="dialog-meta">${escapeHTML(news.source)} · ${escapeHTML(news.time)} · ${escapeHTML(news.readingTime)}</div>
      <p>${escapeHTML(news.summary)}</p>
      <p><strong>Điểm cần nhớ:</strong> Đây là bản tóm tắt minh họa trong MVP NewsTok. Khi kết nối Backend, nội dung, thời gian cập nhật và nguồn trích dẫn sẽ được lấy từ dữ liệu bài báo thực tế.</p>
      <div class="dialog-actions"><a class="source-button" href="${escapeHTML(news.url)}" target="_blank" rel="noopener noreferrer">Truy cập nguồn tham khảo ↗</a><button class="dialog-save" type="button" data-action="save" data-id="${news.id}">${savedNews.has(id) ? "▣ Đã lưu" : "♧ Lưu bài viết"}</button><button class="dialog-comment" type="button" data-action="comments" data-id="${news.id}">▤ Bình luận (${getCommentsCount(id)})</button></div>
    </div>`;
  if (typeof articleDialog.showModal === "function") articleDialog.showModal();
  else articleDialog.setAttribute("open", "");
}

function openSummary(id) {
  const news = newsData.find((item) => item.id === id);
  if (!news) return;
  $("#summaryArticleTitle").textContent = news.title;
  if (typeof summaryDialog.showModal === "function") summaryDialog.showModal();
  else summaryDialog.setAttribute("open", "");
}

function renderComments(id) {
  const comments = Array.isArray(commentsByNews[id]) ? commentsByNews[id] : [];
  $("#commentsCount").textContent = `${comments.length} bình luận`;
  $("#commentsList").innerHTML = comments.length ? [...comments].reverse().map((comment) => `
    <article class="comment-item">
      <div class="comment-avatar">${escapeHTML((comment.name || "A").trim().charAt(0).toUpperCase())}</div>
      <div class="comment-content"><div class="comment-meta"><strong>${escapeHTML(comment.name || "Người đọc NewsTok")}</strong><time>${escapeHTML(comment.time || "Vừa xong")}</time></div><p>${escapeHTML(comment.text)}</p></div>
    </article>`).join("") : `<div class="comments-empty"><span>✎</span><strong>Chưa có bình luận nào</strong><p>Hãy là người đầu tiên chia sẻ suy nghĩ về bài báo này.</p></div>`;
}

function openComments(id) {
  const news = newsData.find((item) => item.id === id);
  if (!news) return;
  activeCommentNewsId = id;
  $("#commentsArticleTitle").textContent = news.title;
  $("#commentText").value = "";
  $("#commentCharCount").textContent = "0/500";
  renderComments(id);
  if (typeof commentsDialog.showModal === "function") commentsDialog.showModal();
  else commentsDialog.setAttribute("open", "");
  $("#commentText").focus();
}

function handleAction(event) {
  const button = event.target.closest("button[data-action]");
  if (!button) return;
  const id = Number(button.dataset.id);
  const action = button.dataset.action;
  if (action === "detail") openArticle(id);
  else if (action === "summary") openSummary(id);
  else if (action === "comments") openComments(id);
  else if (action === "like" || action === "save") toggleAction(id, action);
}

categoryList.addEventListener("click", (event) => {
  const button = event.target.closest("button[data-category]");
  if (button) setCategory(button.dataset.category);
});
newsGrid.addEventListener("click", handleAction);
feedContainer.addEventListener("click", handleAction);
dialogContent.addEventListener("click", (event) => {
  const button = event.target.closest("button[data-action]");
  if (!button) return;
  const id = Number(button.dataset.id);
  if (button.dataset.action === "save") {
    toggleAction(id, "save");
    if (articleDialog.open) openArticle(id);
  } else if (button.dataset.action === "comments") {
    openComments(id);
  }
});

searchInput.addEventListener("input", () => {
  searchKeyword = searchInput.value.trim();
  renderAll();
});
$("#clearSearch").addEventListener("click", () => {
  searchInput.value = "";
  searchKeyword = "";
  renderAll();
  searchInput.focus();
});
$("#resetFilters").addEventListener("click", () => {
  searchInput.value = "";
  searchKeyword = "";
  setCategory("Tất cả");
});

$("#openFeed").addEventListener("click", () => {
  newsSection.hidden = true;
  feedView.hidden = false;
  renderFeed();
  window.scrollTo({top:0,behavior:"smooth"});
});
$("#closeFeed").addEventListener("click", () => {
  feedView.hidden = true;
  newsSection.hidden = false;
  window.scrollTo({top:newsSection.offsetTop - 90,behavior:"smooth"});
});
$("#closeDialog").addEventListener("click", () => articleDialog.close());
$("#closeSummaryDialog").addEventListener("click", () => summaryDialog.close());
$("#closeCommentsDialog").addEventListener("click", () => commentsDialog.close());
$("#commentText").addEventListener("input", () => {
  $("#commentCharCount").textContent = `${$("#commentText").value.length}/500`;
});
$("#commentForm").addEventListener("submit", (event) => {
  event.preventDefault();
  if (activeCommentNewsId === null) return;
  const text = $("#commentText").value.trim();
  if (!text) { $("#commentText").focus(); return; }
  const name = $("#commentName").value.trim() || "Người đọc NewsTok";
  if (!Array.isArray(commentsByNews[activeCommentNewsId])) commentsByNews[activeCommentNewsId] = [];
  commentsByNews[activeCommentNewsId].push({name, text, time: new Intl.DateTimeFormat("vi-VN", {dateStyle:"short", timeStyle:"short"}).format(new Date())});
  persistComments();
  renderComments(activeCommentNewsId);
  $("#commentText").value = "";
  $("#commentCharCount").textContent = "0/500";
  renderAll();
  showToast("Đã đăng bình luận của bạn.");
});
commentsDialog.addEventListener("click", (event) => {
  if (event.target === commentsDialog) commentsDialog.close();
});
summaryDialog.addEventListener("click", (event) => {
  if (event.target === summaryDialog) summaryDialog.close();
});
articleDialog.addEventListener("click", (event) => {
  if (event.target === articleDialog) articleDialog.close();
});
document.addEventListener("keydown", (event) => {
  if (event.key === "Escape" && articleDialog.open) articleDialog.close();
  if (event.key === "Escape" && summaryDialog.open) summaryDialog.close();
  if (event.key === "Escape" && commentsDialog.open) commentsDialog.close();
});

const dateFormatter = new Intl.DateTimeFormat("vi-VN", {day:"2-digit",month:"long",year:"numeric"});
$("#todayLabel").textContent = dateFormatter.format(new Date()).toUpperCase();
renderAll();
