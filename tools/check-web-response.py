"""Read-only IV2001 check for spec/30-processes/web-ui.md, GET /."""
import gzip
import http.client
import json
import sys

def check(host):
    conn = http.client.HTTPConnection(host, timeout=8)
    conn.request("GET", "/", headers={"Accept-Encoding": "gzip", "Connection": "close"})
    response = conn.getresponse()
    assert response.status == 200 and not response.headers.defects, response.headers.defects
    assert response.getheader("Content-Encoding") == "gzip"
    size = int(response.getheader("Content-Length", "-1"))
    body = response.read()
    assert len(body) == size and size > 0, (len(body), size)
    html = gzip.decompress(body).decode("utf-8")
    assert "</html>" in html and "/api/status" in html
    conn.close()
    conn.request("GET", "/api/status")
    status = json.load(conn.getresponse())
    conn.close()
    print(status["fw"], status["ota"]["bank"], len(body), "bytes, gzip + status OK")

if __name__ == "__main__":
    check(sys.argv[1])
