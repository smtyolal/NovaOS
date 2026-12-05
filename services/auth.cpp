// NovaOS kurumsal yetkilendirme (C++ RAII) — Faz 8 olgunlastirma
// Ilke: varsayilan inkar (deny-by-default). Roller: admin > operator > viewer.
//   admin: hersey; operator: read+write; viewer: yalnizca read.
// Kilitlenme: art arda 5 basarisiz girisim -> hesap kilitlenir (kaba-kuvvet disiplini).
// Denetim: her ret Logger'a dusulur (logger.cpp log(), seviye 2=uyari).
#include <string>
#include <unordered_map>
struct User {
  std::string name;
  std::string role;   // "admin" | "operator" | "viewer"
  bool active = true;
  int fails = 0;      // art arda basarisizlik
  bool locked = false;
};
class Auth {
  std::unordered_map<std::string, User> db;
  static const int KILIT_ESIGI = 5;
  bool rol_ok(const std::string& rol, const std::string& act) {
    if (rol == "admin") return true;
    if (act == "read") return true;              // operator + viewer okur
    if (rol == "operator" && act == "write") return true;
    return false;
  }
 public:
  void addUser(const std::string& n, const std::string& r) {
    User u;
    u.name = n;
    u.role = (r == "admin" || r == "operator") ? r : "viewer";
    u.active = true;
    db[n] = u;
  }
  void deactivate(const std::string& n) {
    auto it = db.find(n);
    if (it != db.end()) it->second.active = false;
  }
  void unlock(const std::string& n) {
    auto it = db.find(n);
    if (it != db.end()) { it->second.locked = false; it->second.fails = 0; }
  }
  // 0=izin, -1=bilinmiyor/pasif/kilitli, -2=rol yetmez
  int can(const std::string& n, const std::string& act) {
    auto it = db.find(n);
    if (it == db.end() || !it->second.active || it->second.locked) return -1;
    if (!rol_ok(it->second.role, act)) return -2;
    return 0;
  }
  // Girisim sonucu islenir: basarili sifirlar, basarisiz kilitleyebilir.
  // Donus: can() ile ayni kodlar.
  int attempt(const std::string& n, const std::string& act, bool ok) {
    auto it = db.find(n);
    if (it == db.end() || !it->second.active || it->second.locked) return -1;
    if (!ok) {
      if (++it->second.fails >= KILIT_ESIGI) it->second.locked = true;
      return rol_ok(it->second.role, act) ? 0 : -2;
    }
    it->second.fails = 0;
    return rol_ok(it->second.role, act) ? 0 : -2;
  }
  bool isLocked(const std::string& n) const {
    auto it = db.find(n);
    return it != db.end() && it->second.locked;
  }
};
