// NovaOS merkezi log servisi — Faz 8 olgunlastirma
// Halka tampon (4096 girdi): dolunca en eski duser, tasma YOK, ayirma YOK.
// Seviyeler: 0=bilgi, 1=olay, 2=uyari, 3=kritik. Suzgec: min_level alti dusurulmez.
// tick: cagiran verir (cekirdekte pit_get_ticks, hostta test sayaci).
#include <string>
#include <vector>
struct Event { unsigned long t; std::string src, msg; int lvl; };
class Logger {
  std::vector<Event> buf;   // halka: [head] en eski
  size_t head = 0, dolu = 0;
  int min_level = 0;
 public:
  Logger() { buf.resize(4096); }
  void setLevel(int l) { min_level = l < 0 ? 0 : (l > 3 ? 3 : l); }
  void log(unsigned long tick, const std::string& s, const std::string& m, int l = 1) {
    if (l < min_level) return;                    // suzgec: sessiz dusurme
    if (l < 0) l = 0; if (l > 3) l = 3;
    buf[(head + dolu) % buf.size()] = {tick, s, m, l};
    if (dolu < buf.size()) dolu++;
    else head = (head + 1) % buf.size();          // en eski duser
  }
  size_t size() const { return dolu; }
  // i. en yeni girdi (0=en yeni): aralik disi -> false
  bool latest(size_t i, Event& out) const {
    if (i >= dolu) return false;
    out = buf[(head + dolu - 1 - i) % buf.size()];
    return true;
  }
  size_t countLevel(int l) const {
    size_t n = 0;
    for (size_t i = 0; i < dolu; i++)
      if (buf[(head + i) % buf.size()].lvl == l) n++;
    return n;
  }
  void clear() { head = 0; dolu = 0; }
};
