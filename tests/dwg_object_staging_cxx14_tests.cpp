// SPDX-License-Identifier: GPL-2.0-or-later
// Generated DWG object encoding and staged-buffer alias controls.
#include "drw_objects.h"
#include "intern/dwgbufferw.h"
#include <cstdlib>
#include <iomanip>
#include <iostream>
#include <new>
#include <vector>

namespace {
long failAfter = -1;
long allocationCount = 0;
bool countAllocations = false;
} // namespace
void *operator new(std::size_t n) {
  if (countAllocations) {
    ++allocationCount;
    if (failAfter == 0)
      throw std::bad_alloc();
    if (failAfter > 0)
      --failAfter;
  }
  if (void *p = std::malloc(n ? n : 1))
    return p;
  throw std::bad_alloc();
}
void operator delete(void *p) noexcept { std::free(p); }
void operator delete(void *p, std::size_t) noexcept { std::free(p); }

struct Style : DRW_TableStyle {
  using DRW_TableStyle::encodeDwg;
};
struct Map : DRW_CellStyleMap {
  using DRW_CellStyleMap::encodeDwg;
};
struct Field : DRW_Field {
  using DRW_Field::encodeDwg;
};
struct FieldList : DRW_FieldList {
  using DRW_FieldList::encodeDwg;
};

static Style makeStyle() {
  Style t;
  t.handle = 0x6b;
  t.parentHandle = 0x6a;
  t.xDictHandle = 0xdb;
  t.reactorHandles = {0x6a, 0x9c};
  t.setDwgCommonObjectState(2, 0u, false);
  t.m_name = "Standard";
  t.m_horizontalCellMargin = t.m_verticalCellMargin = 1.5;
  for (int i = 0; i < 3; ++i) {
    DRW_TableStyleRowStyle r;
    r.m_textStyleHandle = 0x11;
    r.m_textHeight = 4.5 + i;
    r.m_textAlignment = 5;
    r.m_fillColor = 256;
    r.m_textColorCmc.m_method = 0xc1;
    r.m_fillColorCmc.m_method = 0xc8;
    r.m_fillColorCmc.setRawDwgPackedValue(0xc8000000u);
    for (int j = 0; j < 6; ++j) {
      DRW_TableStyleBorder b;
      b.m_edgeFlags = 1 << j;
      b.m_lineWeight = -2;
      b.m_visible = 1;
      b.m_colorCmc.m_method = 0xc1;
      r.m_borders.push_back(b);
    }
    t.m_rowStyles.push_back(r);
  }
  return t;
}
static Map makeMap() {
  Map m;
  m.handle = 0xe510;
  m.parentHandle = 0x10;
  DRW_TableStyleCellStyle s;
  s.m_type = 5;
  s.m_hasData = true;
  s.m_id = 101;
  s.m_styleClass = 2;
  s.m_name = "Generated style";
  s.m_contentFormat.m_cellAlignment = 1;
  s.m_contentFormat.m_textHeight = 1.75;
  s.m_contentFormat.m_textStyleHandle = 0xe511;
  DRW_TableStyleBorder b;
  b.m_edgeFlags = 1;
  b.m_lineWeight = 25;
  b.m_visible = 1;
  b.m_color = 3;
  s.m_borders.push_back(b);
  m.m_cellStyles.push_back(s);
  return m;
}
static Field makeField() {
  Field f;
  f.handle = 0xa501;
  f.parentHandle = 0x10;
  f.m_evaluatorId = "AcObjProp";
  f.m_fieldCode = "%<\\AcVar CustomField>%";
  f.m_value.m_dataType = 2;
  f.m_value.m_value.addDouble(140, 23.5);
  f.m_valueString = "23.5";
  f.m_valueStringLength = 4;
  f.m_childHandles = {0xa502};
  f.m_objectHandles = {0xa503};
  return f;
}
static FieldList makeList() {
  FieldList f;
  f.handle = 0xa502;
  f.parentHandle = 0x10;
  f.m_fieldHandles = {0xa501, 0xa504};
  return f;
}
static void show(const dwgBufferW &b) {
  std::cout << ' ' << unsigned(b.bitPos()) << ':' << b.isGood() << ':';
  for (auto x : b.data())
    std::cout << std::hex << std::setw(2) << std::setfill('0') << unsigned(x);
  std::cout << std::dec << '[';
  for (const auto &h : b.handleOccurrences())
    std::cout << unsigned(h.code) << ',' << h.reference << ',' << h.startBit
              << ',' << h.endBit << ';';
  std::cout << ']';
}
static bool same(const dwgBufferW &a, const dwgBufferW &b) {
  if (a.data() != b.data() || a.bitPos() != b.bitPos() ||
      a.isGood() != b.isGood() ||
      a.handleOccurrences().size() != b.handleOccurrences().size())
    return false;
  for (std::size_t i = 0; i < a.handleOccurrences().size(); ++i) {
    const auto &x = a.handleOccurrences()[i];
    const auto &y = b.handleOccurrences()[i];
    if (x.code != y.code || x.reference != y.reference ||
        x.startBit != y.startBit || x.endBit != y.endBit)
      return false;
  }
  return true;
}
struct Streams {
  dwgBufferW body, strings, handles;
  Streams() {
    body.putRawChar8(0xa5);
    strings.putRawChar8(0xb6);
    handles.putRawChar8(0xc7);
    body.putBit(1);
    strings.putBit(0);
    handles.putBit(1);
  }
  dwgBufferW *str(int a) { return a == 1 || a == 2 ? &body : &strings; }
  dwgBufferW *hdl(int a) {
    return a == 1 || a == 3 ? &body : a == 4 ? str(a) : &handles;
  }
  bool sameAs(const Streams &x) const {
    return same(body, x.body) && same(strings, x.strings) &&
           same(handles, x.handles);
  }
};
template <typename T>
static bool check(const char *name, const T &value, DRW::Version version) {
  for (int alias = 0; alias < 5; ++alias) {
    Streams clean;
    allocationCount = 0;
    failAfter = -1;
    countAllocations = true;
    bool result = value.encodeDwg(version, &clean.body, clean.str(alias),
                                  clean.hdl(alias));
    countAllocations = false;
    const long allocations = allocationCount;
    std::cout << name << ' ' << int(version) << ' ' << alias << ' ' << result;
    show(clean.body);
    show(clean.strings);
    show(clean.handles);
    std::cout << " allocations=" << allocations << '\n';
    if (!result || allocations <= 0)
      return false;
    for (long offset = 0; offset < allocations; ++offset) {
      Streams trial;
      const Streams initial = trial;
      allocationCount = 0;
      failAfter = offset;
      countAllocations = true;
      const bool encoded = value.encodeDwg(version, &trial.body,
                                           trial.str(alias), trial.hdl(alias));
      countAllocations = false;
      failAfter = -1;
      if (encoded || !trial.sameAs(initial))
        return false;
      if (!value.encodeDwg(version, &trial.body, trial.str(alias),
                           trial.hdl(alias)) ||
          !trial.sameAs(clean))
        return false;
    }
  }
  return true;
}
int main() {
  dwgBufferW source;
  source.putRawChar8(0x42);
  DwgBufferStage staged;
  staged.emplace(source);
  source.putRawChar8(0x31);
  if ((*staged).data().size() != 1u || (*staged).data()[0] != 0x42)
    return 1;
  staged.emplace(source);
  if ((*staged).data() != source.data())
    return 1;
  const Style s = makeStyle();
  const Map m = makeMap();
  const Field f = makeField();
  const FieldList l = makeList();
  bool ok = true;
  for (auto v : {DRW::AC1018, DRW::AC1021})
    ok = check("style", s, v) && ok;
  ok = check("map", m, DRW::AC1021) && ok;
  for (auto v : {DRW::AC1018, DRW::AC1021, DRW::AC1024}) {
    ok = check("field", f, v) && ok;
    ok = check("list", l, v) && ok;
  }
  return ok ? 0 : 1;
}
