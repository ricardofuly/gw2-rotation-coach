#include "http.hpp"

#include <windows.h>
#include <winhttp.h>

#include <vector>

namespace rc::plugin {
namespace {

std::wstring widen(const std::string& s) {
  if (s.empty()) return {};
  int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), nullptr, 0);
  std::wstring w(static_cast<size_t>(n), L'\0');
  MultiByteToWideChar(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), w.data(), n);
  return w;
}

struct Handle {
  HINTERNET h = nullptr;
  explicit Handle(HINTERNET x) : h(x) {}
  ~Handle() { if (h) WinHttpCloseHandle(h); }
  Handle(const Handle&) = delete;
  Handle& operator=(const Handle&) = delete;
  explicit operator bool() const { return h != nullptr; }
};

}  // namespace

std::optional<std::string> winHttpGet(const std::string& url) {
  std::wstring wurl = widen(url);
  URL_COMPONENTS parts{};
  parts.dwStructSize = sizeof(parts);
  wchar_t host[256]{};
  wchar_t path[2048]{};
  parts.lpszHostName = host;
  parts.dwHostNameLength = static_cast<DWORD>(std::size(host));
  parts.lpszUrlPath = path;
  parts.dwUrlPathLength = static_cast<DWORD>(std::size(path));
  wchar_t extra[2048]{};
  parts.lpszExtraInfo = extra;
  parts.dwExtraInfoLength = static_cast<DWORD>(std::size(extra));
  if (!WinHttpCrackUrl(wurl.c_str(), 0, 0, &parts)) return std::nullopt;
  if (parts.nScheme != INTERNET_SCHEME_HTTPS) return std::nullopt;  // HTTPS only

  Handle session(WinHttpOpen(L"GW2RotationCoach/0.1", WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY, WINHTTP_NO_PROXY_NAME,
                             WINHTTP_NO_PROXY_BYPASS, 0));
  if (!session) return std::nullopt;
  WinHttpSetTimeouts(session.h, 5000, 5000, 10000, 15000);
  Handle conn(WinHttpConnect(session.h, host, parts.nPort, 0));
  if (!conn) return std::nullopt;
  std::wstring target = std::wstring(path) + extra;
  Handle req(WinHttpOpenRequest(conn.h, L"GET", target.c_str(), nullptr, WINHTTP_NO_REFERER,
                                WINHTTP_DEFAULT_ACCEPT_TYPES, WINHTTP_FLAG_SECURE));
  if (!req) return std::nullopt;
  if (!WinHttpSendRequest(req.h, WINHTTP_NO_ADDITIONAL_HEADERS, 0, WINHTTP_NO_REQUEST_DATA, 0, 0, 0)) return std::nullopt;
  if (!WinHttpReceiveResponse(req.h, nullptr)) return std::nullopt;

  DWORD status = 0, size = sizeof(status);
  WinHttpQueryHeaders(req.h, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, WINHTTP_HEADER_NAME_BY_INDEX,
                      &status, &size, WINHTTP_NO_HEADER_INDEX);
  if (status != 200) return std::nullopt;

  std::string body;
  constexpr size_t kMaxBody = 8 * 1024 * 1024;
  for (;;) {
    DWORD avail = 0;
    if (!WinHttpQueryDataAvailable(req.h, &avail)) return std::nullopt;
    if (avail == 0) break;
    std::vector<char> buf(avail);
    DWORD read = 0;
    if (!WinHttpReadData(req.h, buf.data(), avail, &read)) return std::nullopt;
    body.append(buf.data(), read);
    if (body.size() > kMaxBody) return std::nullopt;
  }
  return body;
}

}  // namespace rc::plugin
