// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <initializer_list>
#include <iostream>
#include <string>

inline void plotDumpText(const std::string& s) {
    constexpr char h[] = "0123456789abcdef";
    for (unsigned char c : s) std::cout << h[c >> 4] << h[c & 15];
}

template<class Plot>
void writePlotFields(const Plot& x) {
    for (const auto* s : {&x.pageSetupName, &x.printerConfig, &x.paperSize,
                          &x.plotViewName, &x.currentStyleSheet}) {
        std::cout << '\t'; plotDumpText(*s);
    }
    std::cout << '\t' << x.plotLayoutFlags << '\t' << x.marginLeft << '\t' << x.marginBottom
        << '\t' << x.marginRight << '\t' << x.marginTop << '\t' << x.paperWidth
        << '\t' << x.paperHeight << '\t' << x.plotOriginX << '\t' << x.plotOriginY
        << '\t' << x.paperUnits << '\t' << x.plotRotation << '\t' << x.plotType
        << '\t' << x.windowMinX << '\t' << x.windowMinY << '\t' << x.windowMaxX
        << '\t' << x.windowMaxY << '\t' << x.realWorldUnits << '\t' << x.drawingUnits
        << '\t' << x.scaleType << '\t' << x.scaleFactor << '\t' << x.paperImageOriginX
        << '\t' << x.paperImageOriginY << '\t' << x.shadePlotMode << '\t'
        << x.shadePlotResLevel << '\t' << x.shadePlotCustomDPI << '\t'
        << x.plotViewHandle.ref64 << '\t' << x.shadePlotHandle.ref64;
}
