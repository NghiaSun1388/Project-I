"""Isolated HTTP lifecycle check for the local C++ backend (Python 3 stdlib only)."""
import json
import os
import shutil
import subprocess
import sys
import tempfile
import time
import urllib.error
import urllib.request
from pathlib import Path


def request(url, method="GET", payload=None, raw_body=None, extra_headers=None):
    data = raw_body if raw_body is not None else (None if payload is None else json.dumps(payload).encode())
    headers = {"Content-Type": "application/json"}
    headers.update(extra_headers or {})
    req = urllib.request.Request(url, data=data, method=method,
                                 headers=headers)
    try:
        with urllib.request.urlopen(req, timeout=2) as response:
            return response.status, json.loads(response.read())
    except urllib.error.HTTPError as exc:
        return exc.code, json.loads(exc.read())


def main():
    exe = Path(sys.argv[1] if len(sys.argv) > 1 else "backend/newstok_backend.exe").resolve()
    repo = Path(__file__).resolve().parents[1]
    with tempfile.TemporaryDirectory(prefix="newstok-e2e-") as temp:
        work = Path(temp)
        shutil.copytree(repo / "backend" / "data", work / "data")
        env = os.environ.copy()
        env["NEWSTOK_DB_PATH"] = str(work / "newstok-test.db")
        env["NEWSTOK_DISABLE_AUTO_COLLECT"] = "1"
        env["NEWSTOK_ADMIN_TOKEN"] = "e2e-admin-token"
        env["OPENAI_API_KEY"] = ""
        toolchain_bin = os.environ.get("NEWSTOK_TOOLCHAIN_BIN", r"C:\msys64\ucrt64\bin")
        env["PATH"] = toolchain_bin + os.pathsep + env.get("PATH", "")
        proc = subprocess.Popen([str(exe)], cwd=work, stdout=subprocess.DEVNULL,
                                stderr=subprocess.DEVNULL, env=env)
        try:
            for _ in range(60):
                try:
                    if request("http://127.0.0.1:8080/api/health")[0] == 200:
                        break
                except OSError:
                    time.sleep(0.1)
            else:
                raise AssertionError("backend did not become healthy")

            status, first = request("http://127.0.0.1:8080/api/feed?userId=e2e&limit=1")
            assert status == 200 and len(first["data"]) == 1 and first["hasMore"]
            article_id = first["data"][0]["id"]
            status, list_result = request("http://127.0.0.1:8080/api/news?search=AI&category=C%C3%B4ng%20ngh%E1%BB%87")
            assert status == 200 and list_result["count"] >= 1
            status, summary = request(f"http://127.0.0.1:8080/api/news/{article_id}/summary")
            assert status == 200 and "summaryStatus" in summary["data"]
            status, unauthorized = request(f"http://127.0.0.1:8080/api/admin/news/{article_id}/summarize", "POST")
            assert status == 401 and unauthorized["status"] == "error"
            status, unauthorized_collect = request("http://127.0.0.1:8080/api/admin/collect", "POST")
            assert status == 401 and unauthorized_collect["status"] == "error"
            status, run_history = request("http://127.0.0.1:8080/api/admin/collector/runs",
                                          extra_headers={"X-Admin-Token": "e2e-admin-token"})
            assert status == 200 and isinstance(run_history["data"], list)
            status, unavailable = request(f"http://127.0.0.1:8080/api/admin/news/{article_id}/summarize", "POST",
                                          extra_headers={"X-Admin-Token": "e2e-admin-token"})
            assert status == 502 and unavailable["summaryStatus"] == "pending"
            status, detail = request(f"http://127.0.0.1:8080/api/news/{article_id}")
            assert status == 200 and detail["data"]["id"] == article_id
            comments_url = f"http://127.0.0.1:8080/api/news/{article_id}/comments"
            status, before_comments = request(comments_url)
            assert status == 200 and isinstance(before_comments["data"], list)
            status, comment = request(comments_url,
                                      "POST", {"name": "E2E", "text": "Lifecycle check"})
            assert status == 201 and comment["data"]["text"] == "Lifecycle check"
            status, after_comments = request(comments_url)
            assert status == 200 and any(row["text"] == "Lifecycle check" for row in after_comments["data"])
            for invalid_body in ({"text": "  "}, {"name": "x" * 31, "text": "ok"},
                                 {"name": "E2E", "text": "x" * 501}, {"name": "E2E"}):
                status, error = request(comments_url, "POST", invalid_body)
                assert status == 400 and error["status"] == "error"
            status, error = request(comments_url, "POST", raw_body=b"{invalid json")
            assert status == 400 and error["status"] == "error"
            status, _ = request("http://127.0.0.1:8080/api/news/999999/comments")
            assert status == 404
            status, _ = request("http://127.0.0.1:8080/api/interactions", "POST",
                                {"userId": "e2e", "newsId": article_id, "type": "view"})
            assert status == 201
            for action in ("like", "like", "unlike", "bookmark", "unbookmark", "dwell", "share"):
                status, _ = request("http://127.0.0.1:8080/api/interactions", "POST",
                                    {"userId": "e2e", "newsId": article_id, "type": action, "durationMs": 1200})
                assert status == 201
            status, cursor_page = request("http://127.0.0.1:8080/api/feed?userId=e2e&limit=1&cursor=" + first["nextCursor"])
            assert status == 200 and cursor_page["data"] and cursor_page["data"][0]["id"] != article_id
            status, next_page = request("http://127.0.0.1:8080/api/feed?userId=e2e&limit=10")
            assert status == 200 and article_id not in [n["id"] for n in next_page["data"]]
            status, invalid = request("http://127.0.0.1:8080/api/interactions", "POST",
                                      {"userId": "e2e", "newsId": article_id, "type": "bogus"})
            assert status == 400 and invalid["status"] == "error"
            print("PASS: SQLite migration, news/filter, comments API/validation, summary fallback/admin guard, feed/interactions")
        finally:
            proc.terminate()
            try:
                proc.wait(timeout=3)
            except subprocess.TimeoutExpired:
                proc.kill()


if __name__ == "__main__":
    main()
