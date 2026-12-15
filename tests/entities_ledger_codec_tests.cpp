#include "dx_iface.h"
#include <cstdlib>
#include <functional>
#include <iostream>
#include <memory>
#include <new>
#include <stdexcept>
#include <vector>
static long allocations = -1;
void *operator new(std::size_t n) {
  if (allocations == 0)
    throw std::bad_alloc();
  if (allocations > 0)
    --allocations;
  if (auto p = std::malloc(n ? n : 1))
    return p;
  throw std::bad_alloc();
}
void *operator new[](std::size_t n) { return ::operator new(n); }
void operator delete(void *p) noexcept { std::free(p); }
void operator delete[](void *p) noexcept { std::free(p); }
void operator delete(void *p, std::size_t) noexcept { std::free(p); }
void operator delete[](void *p, std::size_t) noexcept { std::free(p); }
using S = DRW_DxfEntitiesSource;
using M = DRW_DxfEntitiesDeliverySource;
using T = dxfRW::DxfEntitiesDeliveryTicketPtr;
class DxIfaceStandardDwgCaptureTestAccess {
public:
  static bool fault(dxfRW &r, const S &s, const M &m, long n, bool manifest,
                    bool &failed) {
    r.beginDxfEntitiesDelivery();
    std::size_t index = (std::numeric_limits<std::size_t>::max)();
    if (manifest) {
      index = r.captureDxfEntitiesSource(s);
      if (r.m_dxfEntitiesDelivery.state.failed)
        return false;
    }
    allocations = n;
    if (manifest)
      r.captureDxfEntitiesManifest(index, m);
    else
      index = r.captureDxfEntitiesSource(s);
    allocations = -1;
    failed = r.m_dxfEntitiesDelivery.state.failed;
    if (failed)
      return !r.m_dxfEntitiesDelivery.state.complete &&
             (manifest ? !r.m_dxfEntitiesDelivery.scopes[index].delivered
                       : r.m_dxfEntitiesDelivery.scopes.empty());
    return index < r.m_dxfEntitiesDelivery.scopes.size() &&
           (!manifest || r.m_dxfEntitiesDelivery.scopes[index].delivered);
  }
};
struct Receiver : dx_iface {
  dxfRW *codec = nullptr;
  bool source = true, delivery = true, reenter = false, rejected = false;
  int phase = 0;
  std::vector<S> physical;
  std::vector<M> manifests;
  std::vector<T> tickets, mtickets;
  std::string order;
  bool wantsDxfEntitiesSource() const override { return source; }
  bool wantsDxfEntitiesDeliverySource() const override { return delivery; }
  void addHeader(const DRW_Header *) override {}
  void addPoint(const DRW_Point &) override {
    order += 'P';
    if (phase == 1)
      throw std::runtime_error("point");
  }
  void addDxfEntitiesSource(const S &v) override {
    order += 'S';
    tickets.push_back(codec->dxfEntitiesSourceTicket(v));
    physical.push_back(v);
    if (reenter) {
      std::string nested;
      rejected = !codec->readAscii(this, false, nested) &&
                 !codec->enableDxfEntitiesDeliveryLedger();
    }
    if (phase == 2)
      throw std::runtime_error("source");
  }
  void addDxfEntitiesDeliverySource(const M &v) override {
    order += 'M';
    mtickets.push_back(codec->dxfEntitiesManifestTicket(v));
    manifests.push_back(v);
    if (phase == 3)
      throw std::runtime_error("manifest");
  }
  void reset() {
    physical.clear();
    manifests.clear();
    tickets.clear();
    mtickets.clear();
    order.clear();
  }
};
const std::string doc =
    "0\nSECTION\n2\nHEADER\n9\n$ACADVER\n1\nAC1018\n9\n$DWGCODEPAGE\n3\nANSI_"
    "1252\n0\nENDSEC\n0\nSECTION\n2\nENTITIES\n0\nPOINT\n5\n101\n8\n0\n10\n1."
    "0\n70\n7\n999\ncomment\n20\n2\n0\nENDSEC\n0\nSECTION\n"
    "2\nENTITIES\n0\nPOINT\n5\n102\n8\n0\n10\n3\n20\n4\n0\nENDSEC\n0\nEOF\n";
#define CHECK(x)                                                               \
  do {                                                                         \
    if (!(x)) {                                                                \
      std::cerr << "fail line " << __LINE__ << " " << #x << "\n";              \
      return 1;                                                                \
    }                                                                          \
  } while (0)
// Test-only correspondence for the selected generated OLE source. It does
// not establish owner meaning, output support, or native layout semantics.
struct OleObservation { std::uint32_t handle, owner; int space, type; };
struct OleDelivery { std::uint64_t scope; std::size_t index; DRW_DxfEntitiesDeliveryEvent event; };
struct OleReceiver final : Receiver {
  std::vector<OleObservation> ole;
  std::vector<OleDelivery> begun, ended;
  bool active = false, orderValid = true, suppressCallback = false;
  unsigned callbackCount = 0;
  void recordCallback() {
    if (!suppressCallback && (!active || ++callbackCount != 1u)) orderValid = false;
  }
  void addOle2Frame(const DRW_Ole2Frame &v) override {
    recordCallback();
    ole.push_back({v.handle, v.parentHandle, v.space, static_cast<int>(v.eType)});
  }
  void addOleFrame(const DRW_OleFrame &v) override {
    recordCallback();
    ole.push_back({v.handle, v.parentHandle, v.space, static_cast<int>(v.eType)});
  }
  void beginDxfEntitiesDelivery(std::uint64_t scope, std::size_t index,
                                const DRW_DxfEntitiesDeliveryEvent &event) override {
    if (active) orderValid = false;
    active = true; callbackCount = 0;
    begun.push_back({scope, index, event});
  }
  void endDxfEntitiesDelivery(std::uint64_t scope, std::size_t index,
                              const DRW_DxfEntitiesDeliveryEvent &event) override {
    if (!active || callbackCount != 1u) orderValid = false;
    active = false;
    ended.push_back({scope, index, event});
  }
  void clearOle() {
    reset(); ole.clear(); begun.clear(); ended.clear();
    active = false; orderValid = true; callbackCount = 0; suppressCallback = false;
  }
};
std::string oleDocument(const std::string &extra = {}, const char *version = "AC1018") {
  return std::string("0\nSECTION\n2\nHEADER\n9\n$ACADVER\n1\n") + version +
      "\n0\nENDSEC\n0\nSECTION\n2\nENTITIES\n"
      "0\nOLE2FRAME\n5\n300\n102\n{ACAD_REACTORS\n330\nABC\n102\n}\n330\n1F\n" + extra +
      "100\nAcDbEntity\n67\n0\n410\nModel\n8\n0\n100\nAcDbOle2Frame\n70\n2\n3\nClient\n"
      "10\n1\n20\n6\n30\n0\n11\n5\n21\n2\n31\n0\n71\n2\n72\n0\n73\n3\n90\n3\n310\n00FF10\n1\nOLE\n"
      "0\nOLEFRAME\n5\n301\n330\n1E\n100\nAcDbEntity\n67\n1\n410\nLayout1\n8\n0\n"
      "100\nAcDbOleFrame\n70\n2\n90\n3\n310\n00FF10\n1\nOLE\n0\nENDSEC\n0\nEOF\n";
}
bool sameOleEvent(const DRW_DxfEntitiesDeliveryEvent &a, const DRW_DxfEntitiesDeliveryEvent &b) {
  return a.dispatch == b.dispatch && a.callback == b.callback && a.origin == b.origin &&
      a.entityType == b.entityType && a.handle == b.handle && a.owner == b.owner && a.hasValue == b.hasValue;
}
bool selectedOleBinding(dxfRW &reader, const OleReceiver &sink, const std::string &input) {
  const auto state = reader.dxfEntitiesDeliveryState();
  if (!state.complete || state.failed || !sink.orderValid || sink.active ||
      sink.physical.size() != 1u || sink.manifests.size() != 1u ||
      sink.tickets.size() != 1u || sink.mtickets.size() != 1u || !sink.tickets[0] ||
      sink.tickets[0] != sink.mtickets[0] || !reader.dxfEntitiesSourceMatches(sink.physical[0], sink.tickets[0]) ||
      !reader.dxfEntitiesManifestMatches(sink.manifests[0], sink.mtickets[0])) return false;
  const auto &source = sink.physical[0]; const auto &manifest = sink.manifests[0];
  if (source.status != S::Status::Complete || manifest.status != M::Status::Complete ||
      source.scopeId != manifest.scopeId || source.records.size() != 2u || manifest.dispatches.size() != 2u ||
      manifest.events.size() != 2u || sink.ole.size() != 2u || sink.begun.size() != 2u || sink.ended.size() != 2u)
    return false;
  for (std::size_t i = 0; i < 2u; ++i) {
    const auto &record = source.records[i]; const auto &dispatch = manifest.dispatches[i];
    const auto &event = manifest.events[i];
    if (record.name != (i ? "OLEFRAME" : "OLE2FRAME") || record.groups.size() != record.rawValues.size() ||
        record.groups.size() != record.spans.size() || record.marker.endOffset < record.marker.beginOffset ||
        record.marker.endOffset > input.size() ||
        input.substr(record.marker.beginOffset, record.marker.endOffset - record.marker.beginOffset) != "0\n" + record.name + "\n" ||
        dispatch.begin.ordinal != record.marker.ordinal || dispatch.begin.beginOffset != record.marker.beginOffset ||
        dispatch.end.ordinal != record.endOrdinal || dispatch.end.beginOffset != record.endOffset ||
        dispatch.firstEvent != i || dispatch.events != 1u || event.dispatch != i || !event.hasValue ||
        event.origin != DRW_DxfEntitiesDeliveryEvent::Origin::Parser || event.handle != sink.ole[i].handle ||
        event.owner != sink.ole[i].owner || event.entityType != sink.ole[i].type ||
        sink.begun[i].scope != source.scopeId || sink.ended[i].scope != source.scopeId ||
        sink.begun[i].index != i || sink.ended[i].index != i ||
        !sameOleEvent(event, sink.begun[i].event) || !sameOleEvent(event, sink.ended[i].event) ||
        event.callback != (i ? DRW_DxfEntitiesCallback::addOleFrame : DRW_DxfEntitiesCallback::addOle2Frame)) return false;
    unsigned self = 0, owner = 0, space = 0, layout = 0; int depth = 0; bool common = false, body = false;
    for (std::size_t n = 0; n < record.groups.size(); ++n) {
      const int code = record.groups[n].code(); const auto &raw = record.rawValues[n]; const auto &span = record.spans[n];
      if (span.endOffset > input.size() || span.endOffset < span.beginOffset ||
          input.substr(span.beginOffset, span.endOffset - span.beginOffset) != std::to_string(code) + "\n" + raw + "\n") return false;
      if (code == 102) {
        if (!raw.empty() && raw[0] == '{') ++depth;
        else if (raw == "}" && depth > 0) --depth;
        else return false;
        continue;
      }
      if (depth) continue;
      if (code == 100) {
        if (raw == "AcDbEntity" && !common && !body) common = true;
        else if (raw == (i ? "AcDbOleFrame" : "AcDbOle2Frame") && common && !body) body = true;
        else return false;
      } else if (code == 5) { if (common || raw != (i ? "301" : "300")) return false; ++self; }
      else if (code == 330) { if (common || raw != (i ? "1E" : "1F")) return false; ++owner; }
      else if (code == 67) { if (!common || body || raw != (i ? "1" : "0")) return false; ++space; }
      else if (code == 410) { if (!common || body || raw != (i ? "Layout1" : "Model")) return false; ++layout; }
    }
    if (depth || !common || !body || self != 1u || owner != 1u || space != 1u || layout != 1u ||
        sink.ole[i].handle != (i ? 0x301u : 0x300u) || sink.ole[i].owner != (i ? 0x1Eu : 0x1Fu) ||
        sink.ole[i].space != static_cast<int>(i)) return false;
  }
  return true;
}
int testOleSourceBinding() {
  dxfRW reader("unused-ole-source.dxf"); OleReceiver sink; sink.codec = &reader;
  CHECK(reader.enableDxfEntitiesDeliveryLedger());
  auto input = oleDocument();
  CHECK(reader.readAscii(&sink, false, input) && selectedOleBinding(reader, sink, input));
  const auto oldTicket = sink.tickets[0];
  auto changed = sink.physical[0];
  for (std::size_t i = 0; i < changed.records[0].groups.size(); ++i)
    if (changed.records[0].groups[i].code() == 410) { changed.records[0].rawValues[i] = "Changed"; break; }
  CHECK(!reader.dxfEntitiesSourceMatches(changed, sink.tickets[0]));
  auto changedManifest = sink.manifests[0]; changedManifest.events[0].handle++;
  CHECK(!reader.dxfEntitiesManifestMatches(changedManifest, sink.mtickets[0]));
  // Withhold the callback observation while retaining an otherwise valid read.
  sink.clearOle(); sink.suppressCallback = true;
  CHECK(reader.readAscii(&sink, false, input) && sink.tickets.size() == 1u && sink.tickets[0] &&
        reader.dxfEntitiesSourceMatches(sink.physical[0], sink.tickets[0]) && !selectedOleBinding(reader, sink, input));
  // Duplicates are in the common scope, outside the nested reactor group.
  sink.clearOle(); input = oleDocument("330\n1F\n");
  CHECK(reader.readAscii(&sink, false, input) && sink.tickets.size() == 1u && sink.tickets[0] &&
        reader.dxfEntitiesSourceMatches(sink.physical[0], sink.tickets[0]) && !selectedOleBinding(reader, sink, input));
  for (const auto &field : {std::string("67\n0\n"), std::string("410\nModel\n")}) {
    sink.clearOle(); input = oleDocument();
    const auto pos = input.find(field); CHECK(pos != std::string::npos); input.insert(pos, field);
    CHECK(reader.readAscii(&sink, false, input) && sink.tickets.size() == 1u && sink.tickets[0] &&
          reader.dxfEntitiesSourceMatches(sink.physical[0], sink.tickets[0]) && !selectedOleBinding(reader, sink, input));
  }
  sink.clearOle(); input = oleDocument();
  CHECK(reader.readAscii(&sink, false, input) && selectedOleBinding(reader, sink, input));
  CHECK(!reader.dxfEntitiesSourceMatches(sink.physical[0], oldTicket));
  sink.clearOle(); input = oleDocument({}, "AC1024");
  CHECK(reader.readAscii(&sink, false, input) && sink.physical.size() == 1u && sink.tickets.size() == 1u &&
        sink.mtickets.size() == 1u && !sink.tickets[0] && !sink.mtickets[0]);
  return 0;
}

int main() {
  dxfRW reader("/tmp/unused.dxf");
  Receiver h;
  h.codec = &reader;
  CHECK(reader.enableDxfEntitiesDeliveryLedger());
  std::string in = doc;
  CHECK(reader.readAscii(&h, false, in));
  auto state = reader.dxfEntitiesDeliveryState();
  CHECK(state.complete && !state.failed && state.scopes == 2 &&
        state.deliveryScopes == 2 && h.order == "PSMPSM");
  for (int i = 0; i < 2; ++i) {
    CHECK(h.tickets[i] && h.mtickets[i] && h.tickets[i] == h.mtickets[i]);
    CHECK(reader.dxfEntitiesSourceMatches(h.physical[i], h.tickets[i]));
    CHECK(reader.dxfEntitiesManifestMatches(h.manifests[i], h.tickets[i]));
    CHECK(!reader.dxfEntitiesSourceMatches(h.physical[i], h.tickets[1 - i]));
    CHECK(!reader.dxfEntitiesManifestMatches(h.manifests[i], h.tickets[1 - i]));
  }
  // An aliased pointer need not point to a ticket at all. Neither match
  // method may dereference it before establishing the codec-owned identity.
  const auto fakePointer =
      reinterpret_cast<const dxfRW::DxfEntitiesDeliveryTicket *>(
          static_cast<std::uintptr_t>(1));
  const T badPointer(h.tickets[0], fakePointer);
  const T badOwner(std::make_shared<int>(7), h.tickets[0].get());
  const T emptyOwner(std::shared_ptr<void>{}, h.tickets[0].get());
  const T emptyOwnerBadPointer(std::shared_ptr<void>{}, fakePointer);
  CHECK(!reader.dxfEntitiesSourceMatches(h.physical[0], badPointer));
  CHECK(!reader.dxfEntitiesManifestMatches(h.manifests[0], badPointer));
  CHECK(!reader.dxfEntitiesSourceMatches(h.physical[0], badOwner));
  CHECK(!reader.dxfEntitiesManifestMatches(h.manifests[0], badOwner));
  CHECK(!reader.dxfEntitiesSourceMatches(h.physical[0], emptyOwner));
  CHECK(!reader.dxfEntitiesManifestMatches(h.manifests[0], emptyOwner));
  CHECK(!reader.dxfEntitiesSourceMatches(h.physical[0], emptyOwnerBadPointer));
  CHECK(
      !reader.dxfEntitiesManifestMatches(h.manifests[0], emptyOwnerBadPointer));
  auto old = h.tickets[0];
  {
    dxfRW other("/tmp/other.dxf");
    Receiver v;
    v.codec = &other;
    CHECK(other.enableDxfEntitiesDeliveryLedger());
    std::string x = doc;
    CHECK(other.readAscii(&v, false, x));
    CHECK(!other.dxfEntitiesSourceMatches(h.physical[0], old));
    CHECK(!reader.dxfEntitiesSourceMatches(v.physical[0], v.tickets[0]));
  }
  unsigned mutations = 0;
  const auto phys = [&](const std::function<void(S &)> &f) {
    auto v = h.physical[0];
    f(v);
    ++mutations;
    return !reader.dxfEntitiesSourceMatches(v, h.tickets[0]);
  };
  CHECK(phys([](S &v) { v.status = S::Status::Quota; }));
  CHECK(phys([](S &v) { v.version = DRW::AC1015; }));
  CHECK(phys([](S &v) { v.binary = !v.binary; }));
  CHECK(phys([](S &v) { ++v.scopeId; }));
  CHECK(phys([](S &v) { ++v.groups; }));
  CHECK(phys([](S &v) { ++v.bytes; }));
  CHECK(phys([](S &v) { ++v.work; }));
  CHECK(phys([](S &v) { ++v.ignoredComments; }));
  for (int where = 0; where < 4; ++where)
    for (int field = 0; field < 4; ++field)
      CHECK(phys([=](S &v) {
        auto *p = where == 0   ? &v.beginMarker
                  : where == 1 ? &v.endMarker
                  : where == 2 ? &v.records[0].marker
                               : &v.records[0].spans[0];
        if (field == 0)
          ++p->ordinal;
        else if (field == 1)
          ++p->beginOffset;
        else if (field == 2)
          ++p->endOffset;
        else
          p->ignoredComment = !p->ignoredComment;
      }));
  CHECK(phys([](S &v) { v.records[0].name += 'X'; }));
  CHECK(phys([](S &v) { ++v.records[0].endOrdinal; }));
  CHECK(phys([](S &v) { ++v.records[0].endOffset; }));
  CHECK(phys([](S &v) { v.records[0].rawValues[0] += '0'; }));
  CHECK(phys([](S &v) { v.records[0].groups[0].addString(5, "other"); }));
  CHECK(phys([](S &v) {
    auto &g = v.records[0].groups[0];
    g.addString(g.code() + 1, *g.content.s);
  }));
  CHECK(phys([](S &v) {
    for (auto &g : v.records[0].groups)
      if (g.type() == DRW_Variant::DOUBLE) {
        g.addDouble(g.code(), g.content.d + 1.);
        return;
      }
  }));
  CHECK(phys([](S &v) {
    for (auto &g : v.records[0].groups)
      if (g.type() == DRW_Variant::INTEGER) {
        g.addInt(g.code(), g.content.i + 1);
        return;
      }
  }));
  CHECK(phys([](S &v) {
    auto &g = v.records[0].groups[0];
    g.setLayerRefName(*g.content.s);
  }));
  CHECK(phys([](S &v) {
    for (auto &g : v.records[0].groups)
      if (g.type() == DRW_Variant::DOUBLE) {
        int c = g.code();
        double d = g.content.d;
        g.addString(c, "hidden");
        g.addDouble(c, d);
        return;
      }
  }));
  CHECK(phys([](S &v) {
    for (auto &g : v.records[0].groups)
      if (g.type() == DRW_Variant::DOUBLE) {
        int c = g.code();
        double d = g.content.d;
        g.addBinary(c, {1u});
        g.addDouble(c, d);
        return;
      }
  }));
  CHECK(phys([](S &v) {
    for (auto &g : v.records[0].groups)
      if (g.type() == DRW_Variant::DOUBLE) {
        int c = g.code();
        double d = g.content.d;
        DRW_Coord x;
        x.x = 1.;
        g.addCoord(c, x);
        g.addDouble(c, d);
        return;
      }
  }));
  CHECK(phys([](S &v) { v.records[0].groups.pop_back(); }));
  CHECK(phys([](S &v) { v.records[0].rawValues.pop_back(); }));
  CHECK(phys([](S &v) { v.records[0].spans.pop_back(); }));
  CHECK(phys([](S &v) { v.records.clear(); }));
  CHECK(phys([](S &v) { v.records.push_back(v.records[0]); }));
  CHECK(phys(
      [](S &v) { v.records[0].groups.push_back(v.records[0].groups[0]); }));
  CHECK(phys([](S &v) {
    v.records[0].rawValues.push_back(v.records[0].rawValues[0]);
  }));
  CHECK(
      phys([](S &v) { v.records[0].spans.push_back(v.records[0].spans[0]); }));
  const auto mani = [&](const std::function<void(M &)> &f) {
    auto v = h.manifests[0];
    f(v);
    ++mutations;
    return !reader.dxfEntitiesManifestMatches(v, h.tickets[0]);
  };
  CHECK(mani([](M &v) { v.status = M::Status::Quota; }));
  CHECK(mani([](M &v) { v.version = DRW::AC1015; }));
  CHECK(mani([](M &v) { v.binary = !v.binary; }));
  CHECK(mani([](M &v) { ++v.scopeId; }));
  CHECK(mani([](M &v) { ++v.bytes; }));
  CHECK(mani([](M &v) { ++v.work; }));
  CHECK(mani([](M &v) { ++v.completedEvents; }));
  for (int where = 0; where < 4; ++where)
    for (int field = 0; field < 4; ++field)
      CHECK(mani([=](M &v) {
        auto *p = where == 0   ? &v.beginMarker
                  : where == 1 ? &v.endMarker
                  : where == 2 ? &v.dispatches[0].begin
                               : &v.dispatches[0].end;
        if (field == 0)
          ++p->ordinal;
        else if (field == 1)
          ++p->beginOffset;
        else if (field == 2)
          ++p->endOffset;
        else
          p->ignoredComment = !p->ignoredComment;
      }));
  CHECK(mani([](M &v) { ++v.dispatches[0].firstEvent; }));
  CHECK(mani([](M &v) { ++v.dispatches[0].events; }));
  CHECK(mani([](M &v) { ++v.events[0].dispatch; }));
  CHECK(mani(
      [](M &v) { v.events[0].callback = DRW_DxfEntitiesCallback::Count; }));
  CHECK(mani([](M &v) {
    v.events[0].origin = DRW_DxfEntitiesDeliveryEvent::Origin::ProxyRendering;
  }));
  CHECK(mani([](M &v) { ++v.events[0].entityType; }));
  CHECK(mani([](M &v) { ++v.events[0].handle; }));
  CHECK(mani([](M &v) { ++v.events[0].owner; }));
  CHECK(mani([](M &v) { v.events[0].hasValue = !v.events[0].hasValue; }));
  CHECK(mani([](M &v) { v.dispatches.clear(); }));
  CHECK(mani([](M &v) { v.events.clear(); }));
  CHECK(mani([](M &v) { v.dispatches.push_back(v.dispatches[0]); }));
  CHECK(mani([](M &v) { v.events.push_back(v.events[0]); }));
  for (int phase = 1; phase <= 3; ++phase) {
    h.reset();
    h.phase = phase;
    in = doc;
    bool threw = false;
    try {
      (void)reader.readAscii(&h, false, in);
    } catch (const std::runtime_error &) {
      threw = true;
    }
    CHECK(threw);
    CHECK(!reader.dxfEntitiesDeliveryState().complete);
    h.reset();
    h.phase = 0;
    in = doc;
    CHECK(reader.readAscii(&h, false, in));
    CHECK(reader.dxfEntitiesSourceMatches(h.physical[0], h.tickets[0]));
    CHECK(!reader.dxfEntitiesSourceMatches(h.physical[0], old));
  }
  h.reset();
  h.reenter = true;
  h.rejected = false;
  in = doc;
  CHECK(reader.readAscii(&h, false, in));
  CHECK(h.rejected &&
        reader.dxfEntitiesSourceMatches(h.physical[0], h.tickets[0]));
  h.reenter = false;
  h.reset();
  in = doc.substr(0, doc.find("0\nSECTION\n2\nENTITIES",
                              doc.find("0\nSECTION\n2\nENTITIES") + 1));
  CHECK(!reader.readAscii(&h, false, in));
  CHECK(!reader.dxfEntitiesDeliveryState().complete);
  CHECK(!reader.dxfEntitiesSourceMatches(h.physical[0], h.tickets[0]));
  h.reset();
  in = doc;
  CHECK(reader.readAscii(&h, false, in));
  CHECK(reader.dxfEntitiesSourceMatches(h.physical[0], h.tickets[0]));
  unsigned faults = 0;
  for (bool manifest : {false, true}) {
    bool success = false;
    for (long n = 0; n < 100 && !success; ++n) {
      bool failed = false;
      CHECK(DxIfaceStandardDwgCaptureTestAccess::fault(
          reader, h.physical[0], h.manifests[0], n, manifest, failed));
      if (failed)
        ++faults;
      else
        success = true;
    }
    CHECK(success);
  }
  CHECK(faults > 2);
  // Calibrate exact aggregate limits, then test each independently one below.
  h.reset();
  h.phase = 0;
  in = doc;
  CHECK(reader.readAscii(&h, false, in));
  auto exact = reader.dxfEntitiesDeliveryState();
  for (int dim = 0; dim < 7; ++dim) {
    const std::size_t used[] = {exact.scopes,     exact.records, exact.groups,
                                exact.dispatches, exact.events,  exact.bytes,
                                exact.work};
    std::size_t limits[] = {1024u,
                            100000u,
                            4000000u,
                            100000u,
                            4000000u,
                            64u * 1024u * 1024u,
                            128u * 1024u * 1024u};
    CHECK(used[dim] > 0);
    limits[dim] = used[dim] - 1u;
    CHECK(reader.enableDxfEntitiesDeliveryLedger(
        limits[0], limits[1], limits[2], limits[3], limits[4], limits[5],
        limits[6]));
    h.reset();
    in = doc;
    CHECK(reader.readAscii(&h, false, in));
    CHECK(reader.dxfEntitiesDeliveryState().failed &&
          !reader.dxfEntitiesDeliveryState().complete);
    CHECK(reader.enableDxfEntitiesDeliveryLedger());
    h.reset();
    in = doc;
    CHECK(reader.readAscii(&h, false, in));
    CHECK(reader.dxfEntitiesSourceMatches(h.physical[0], h.tickets[0]));
  }
  CHECK(reader.enableDxfEntitiesDeliveryLedger(
      1024u, exact.records, exact.groups, exact.dispatches, exact.events,
      exact.bytes, exact.work));
  h.reset();
  in = doc;
  CHECK(reader.readAscii(&h, false, in));
  CHECK(reader.dxfEntitiesDeliveryState().complete);
  h.reset();
  h.delivery = false;
  in = doc;
  CHECK(reader.readAscii(&h, false, in));
  state = reader.dxfEntitiesDeliveryState();
  CHECK(state.complete && state.scopes == 2 && state.deliveryScopes == 0 &&
        h.order == "PSPS" &&
        reader.dxfEntitiesSourceMatches(h.physical[0], h.tickets[0]));
  h.reset();
  h.source = false;
  in = doc;
  CHECK(reader.readAscii(&h, false, in));
  state = reader.dxfEntitiesDeliveryState();
  CHECK(state.complete && state.scopes == 0 && state.deliveryScopes == 0 &&
        h.order == "PP");
  CHECK(testOleSourceBinding() == 0);
  std::cout
      << "mutations=" << mutations
      << " sections=2 forged_tickets=8 cross_reader=1 reentrant=1 "
         "partial_retry=1 "
         "exception_retries=3 allocation_failures="
      << faults
      << " quota_retries=7 source_only=1 default_opt_out=1 order=PSMPSM\n";
  return 0;
}
