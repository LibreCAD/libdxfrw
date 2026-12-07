/******************************************************************************
**  libDXFrw - Library to read/write DXF files (ascii & binary)              **
**                                                                           **
**  Copyright (C) 2016-2021 A. Stebich (librecad@mail.lordofbikes.de)        **
**  Copyright (C) 2011-2015 José F. Soriano, rallazz@gmail.com               **
**                                                                           **
**  This library is free software, licensed under the terms of the GNU       **
**  General Public License as published by the Free Software Foundation,     **
**  either version 2 of the License, or (at your option) any later version.  **
**  You should have received a copy of the GNU General Public License        **
**  along with this program.  If not, see <http://www.gnu.org/licenses/>.    **
******************************************************************************/


#include "libdxfrw.h"
#include "drw_dxf_capabilities.h"
#include <cerrno>
#include <cctype>
#include <exception>
#include <filesystem>
#include <fstream>
#include <functional>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <cstdlib>
#include <limits>
#include <new>
#include <set>
#include <sstream>
#include <cassert>
#include <chrono>
#include <string_view>
#include <type_traits>
#include <typeinfo>
#include <unordered_set>
#include "handle_allocator.h"
#include "intern/drw_textcodec.h"
#include "intern/sabheader.h"
#include "intern/dxfparserlimits.h"
#include "intern/dxfreader.h"
#include "intern/dxfstylefont.h"
#include "intern/dxfnumber.h"
#include "intern/dxf_hex.h"
#include "intern/dxfcode.h"
#include "intern/dxfwriter.h"
#include "intern/dxfmaterial.h"
#include "intern/dxf_staged_output.h"
#include "intern/dxf_raster_output.h"
#include "intern/dxf_symbol_output.h"
#include "intern/dxftransparency.h"
#include "intern/dxf_ac1027_bound_layer.h"
#include "intern/dxftablecapacity.h"
#include "intern/dxftablecontent.h"
#include "intern/dxffield.h"
#include "intern/dxfblockrecord.h"
#include "intern/dxfattdef.h"
#include "intern/dxfcompound.h"
#include "intern/dxftable.h"
#include "intern/dxflayout.h"
#include "intern/dxfviewucs.h"
#include "intern/dxfrendersettings.h"
#include "intern/dxfrenderingsource.h"
#include "intern/dxfblock.h"
#include "intern/dxfblockchildren.h"
#include "intern/dxfentitiessource.h"
#include "intern/dxfwholesource.h"
#include "intern/dxfentitiesauth.h"
#include "intern/dxfmleadercolor.h"
#include "intern/dxfidentitysource.h"
#include "intern/dxfobjectphysicalsource.h"
#include "intern/dxfentitiesdelivery.h"
#include "intern/dxfblockdelivery.h"
#include "intern/drw_dbg.h"
#include "intern/drw_reserve.h"
#include "intern/dwg_dxf_output_transaction.h"
#include "intern/dwgsafety.h"
#include "intern/dwgutil.h"
#include "intern/proxygraphicdecoder.h"

#define FIRSTHANDLE 48

#include "libdxfrw_detail.h"

namespace {
enum class DimensionDstyleProjectionResult {
    Absent,
    Applied,
    Invalid
};
}

namespace {
struct DimensionDstyleValues {
    bool hasTolPlus {false};
    double tolPlus {0.0};
    bool hasTolMinus {false};
    double tolMinus {0.0};
    bool hasGenTol {false};
    int genTol {0};
    bool hasLimGen {false};
    int limGen {0};
    bool hasTolScale {false};
    double tolScale {0.0};
    bool hasTolDecimals {false};
    int tolDecimals {0};
    bool hasAltTolDecimals {false};
    int altTolDecimals {0};
    bool hasTextMove {false};
    int textMove {0};
    bool hasTolAlign {false};
    int tolAlign {0};
    bool hasTolZero {false};
    int tolZero {0};
    bool hasAltZero {false};
    int altZero {0};
    bool hasAltTolZero {false};
    int altTolZero {0};
};
}

namespace {
DimensionDstyleProjectionResult parseDimensionDstyleOverrides(
    const DRW_Dimension& dimension, DimensionDstyleValues& values);
}

namespace {
DimensionDstyleProjectionResult parseDimensionDstyleOverrides(
    const DRW_Dimension& dimension, DimensionDstyleValues& values){
    const auto asciiEquals = [](const std::string& value,
                                const char* expected) {
        if (expected == nullptr || value.size() != std::strlen(expected))
            return false;
        for (std::size_t i = 0; i < value.size(); ++i) {
            if (dxfAsciiUpper(static_cast<unsigned char>(value[i]))
                != dxfAsciiUpper(
                    static_cast<unsigned char>(expected[i])))
                return false;
        }
        return true;
    };
    const auto isString = [](const DRW_Variant* value,
                             const char* expected) {
        return value != nullptr && value->type() == DRW_Variant::STRING
            && value->content.s != nullptr
            && *value->content.s == expected;
    };
    const auto isAsciiString = [&asciiEquals](const DRW_Variant* value,
                                              const char* expected) {
        return value != nullptr && value->type() == DRW_Variant::STRING
            && value->content.s != nullptr
            && asciiEquals(*value->content.s, expected);
    };

    std::size_t dstyleCount = 0;
    bool malformed = false;
    for (std::size_t app = 0; app < dimension.extData.size();) {
        const DRW_Variant* appId = dimension.extData[app].get();
        if (appId == nullptr || appId->code() != 1001) {
            ++app;
            continue;
        }
        std::size_t appEnd = app + 1u;
        while (appEnd < dimension.extData.size()
               && dimension.extData[appEnd] != nullptr
               && dimension.extData[appEnd]->code() != 1001)
            ++appEnd;

        if (isAsciiString(appId, "ACAD")) {
            for (std::size_t marker = app + 1u; marker < appEnd; ++marker) {
                const DRW_Variant* markerValue =
                    dimension.extData[marker].get();
                if (markerValue == nullptr || markerValue->code() != 1000
                    || !isAsciiString(markerValue, "DSTYLE"))
                    continue;
                if (++dstyleCount != 1u) {
                    malformed = true;
                    break;
                }
                if (marker + 1u >= appEnd
                    || !isString(dimension.extData[marker + 1u].get(), "{")) {
                    malformed = true;
                    break;
                }

                const std::size_t open = marker + 1u;
                std::size_t close = appEnd;
                for (std::size_t control = open + 1u;
                     control < appEnd; ++control) {
                    const DRW_Variant* item =
                        dimension.extData[control].get();
                    if (item != nullptr && item->code() == 1002) {
                        if (!isString(item, "}"))
                            malformed = true;
                        else
                            close = control;
                        break;
                    }
                }
                if (close == appEnd || malformed) {
                    malformed = true;
                    break;
                }

                const auto readReal = [](const DRW_Variant* item,
                                         bool& present, double& result) {
                    if (present || item == nullptr || item->code() != 1040
                        || item->type() != DRW_Variant::DOUBLE
                        || !std::isfinite(item->d_val())
                        || item->d_val() < 0.0)
                        return false;
                    result = item->d_val();
                    present = true;
                    return true;
                };
                const auto readInteger = [](const DRW_Variant* item,
                                            bool& present, int& result,
                                            int minimum, int maximum) {
                    if (present || item == nullptr || item->code() != 1070
                        || item->type() != DRW_Variant::INTEGER)
                        return false;
                    const int value = item->i_val();
                    if (value < minimum || value > maximum)
                        return false;
                    result = value;
                    present = true;
                    return true;
                };

                for (std::size_t pair = open + 1u;
                     pair < close && !malformed;) {
                    const DRW_Variant* key = dimension.extData[pair].get();
                    if (pair + 1u >= close || key == nullptr
                        || key->code() != 1070
                        || key->type() != DRW_Variant::INTEGER) {
                        malformed = true;
                        break;
                    }
                    const int variable = key->i_val();
                    const DRW_Variant* item =
                        dimension.extData[pair + 1u].get();
                    if (item == nullptr || item->code() == 1001
                        || item->code() == 1002) {
                        malformed = true;
                        break;
                    }

                    bool valid = true;
                    switch (variable) {
                    case 47:
                        valid = readReal(item, values.hasTolPlus,
                                         values.tolPlus);
                        break;
                    case 48:
                        valid = readReal(item, values.hasTolMinus,
                                         values.tolMinus);
                        break;
                    case 71:
                        valid = readInteger(item, values.hasGenTol,
                                            values.genTol, 0, 1);
                        break;
                    case 72:
                        valid = readInteger(item, values.hasLimGen,
                                            values.limGen, 0, 1);
                        break;
                    case 146:
                        valid = readReal(item, values.hasTolScale,
                                         values.tolScale);
                        break;
                    case 272:
                        valid = readInteger(item, values.hasTolDecimals,
                                            values.tolDecimals, 0, 8);
                        break;
                    case 274:
                        valid = readInteger(item, values.hasAltTolDecimals,
                                            values.altTolDecimals, 0, 8);
                        break;
                    case 279:
                        valid = readInteger(item, values.hasTextMove,
                                            values.textMove, 0, 2);
                        break;
                    case 283:
                        valid = readInteger(item, values.hasTolAlign,
                                            values.tolAlign, 0, 2);
                        break;
                    case 284:
                        valid = readInteger(item, values.hasTolZero,
                                            values.tolZero, 0, 15);
                        break;
                    case 285:
                        valid = readInteger(item, values.hasAltZero,
                                            values.altZero, 0, 15);
                        break;
                    case 286:
                        valid = readInteger(item, values.hasAltTolZero,
                                            values.altTolZero, 0, 15);
                        break;
                    default:
                        // The XDATA pair is retained verbatim. Unknown
                        // DIMSTYLE variables have no typed DRW_Dimension field.
                        break;
                    }
                    if (!valid) {
                        malformed = true;
                        break;
                    }
                    pair += 2u;
                }
                marker = close;
            }
        }
        app = appEnd;
    }

    if (dstyleCount == 0u)
        return DimensionDstyleProjectionResult::Absent;
    if (malformed) {
        DRW_DBG("WARNING: malformed DIMENSION ACAD/DSTYLE XDATA retained without typed projection\n");
        return DimensionDstyleProjectionResult::Invalid;
    }

    return DimensionDstyleProjectionResult::Applied;
}
}

bool dxfRW::buildDimensionDstyleXdata(
    const DRW_Dimension& dimension,
    std::vector<std::shared_ptr<DRW_Variant>>& output) {
    struct Value {
        int variable;
        bool real;
        double realValue;
        int integerValue;
        bool active;
    };

    const auto reject = [this](const char* code, const char* message) {
        m_writeError = true;
        recordOperationDiagnostic(DRW::OperationPhase::Validation,
            DRW::OperationCause::ValidationFailure, code, message);
        return false;
    };
    const auto validNonnegative = [](double value) {
        return std::isfinite(value) && value >= 0.0;
    };
    if (!validNonnegative(dimension.tolPlus)
        || !validNonnegative(dimension.tolMinus)
        || !validNonnegative(dimension.tolScale)
        || dimension.tolDecimals < 0 || dimension.tolDecimals > 8
        || dimension.altTolDecimals < 0 || dimension.altTolDecimals > 8
        || dimension.tolAlign < 0 || dimension.tolAlign > 2
        || dimension.textMove < 0 || dimension.textMove > 2
        || dimension.tolZero < 0 || dimension.tolZero > 15
        || dimension.altZero < 0 || dimension.altZero > 15
        || dimension.altTolZero < 0 || dimension.altTolZero > 15) {
        return reject("dimension-dstyle-value-range",
                      "DIMENSION DSTYLE values are outside their documented ranges");
    }

    const std::vector<Value> values = {
        {47, true, dimension.tolPlus, 0, dimension.tolPlus != 0.0},
        {48, true, dimension.tolMinus, 0, dimension.tolMinus != 0.0},
        {71, false, 0.0, dimension.genTol ? 1 : 0, dimension.genTol},
        {72, false, 0.0, dimension.limGen ? 1 : 0, dimension.limGen},
        {146, true, dimension.tolScale, 0, dimension.tolScale != 0.0},
        {272, false, 0.0, dimension.tolDecimals,
         dimension.tolDecimals != 0},
        {274, false, 0.0, dimension.altTolDecimals,
         dimension.altTolDecimals != 0},
        {279, false, 0.0, dimension.textMove, dimension.textMove != 0},
        {283, false, 0.0, dimension.tolAlign, dimension.tolAlign != 0},
        {284, false, 0.0, dimension.tolZero, dimension.tolZero != 0},
        {285, false, 0.0, dimension.altZero, dimension.altZero != 0},
        {286, false, 0.0, dimension.altTolZero,
         dimension.altTolZero != 0}
    };
    const bool hasActiveValue = std::any_of(values.cbegin(), values.cend(),
        [](const Value& value) { return value.active; });

    DimensionDstyleValues existing;
    const DimensionDstyleProjectionResult parseResult =
        parseDimensionDstyleOverrides(dimension, existing);
    if (parseResult == DimensionDstyleProjectionResult::Invalid) {
        return reject("dimension-dstyle-invalid-xdata",
                      "malformed DIMENSION ACAD/DSTYLE XDATA cannot be rewritten safely");
    }

    const auto matchesExistingValue = [&dimension, &existing](int variable) {
        switch (variable) {
        case 47: return existing.hasTolPlus
                && dimension.tolPlus == existing.tolPlus;
        case 48: return existing.hasTolMinus
                && dimension.tolMinus == existing.tolMinus;
        case 71: return existing.hasGenTol
                && static_cast<int>(dimension.genTol) == existing.genTol;
        case 72: return existing.hasLimGen
                && static_cast<int>(dimension.limGen) == existing.limGen;
        case 146: return existing.hasTolScale
                && dimension.tolScale == existing.tolScale;
        case 272: return existing.hasTolDecimals
                && dimension.tolDecimals == existing.tolDecimals;
        case 274: return existing.hasAltTolDecimals
                && dimension.altTolDecimals == existing.altTolDecimals;
        case 279: return existing.hasTextMove
                && dimension.textMove == existing.textMove;
        case 283: return existing.hasTolAlign
                && dimension.tolAlign == existing.tolAlign;
        case 284: return existing.hasTolZero
                && dimension.tolZero == existing.tolZero;
        case 285: return existing.hasAltZero
                && dimension.altZero == existing.altZero;
        case 286: return existing.hasAltTolZero
                && dimension.altTolZero == existing.altTolZero;
        default: return false;
        }
    };
    const auto currentValue = [&values](int variable) -> const Value* {
        const auto found = std::find_if(values.cbegin(), values.cend(),
            [variable](const Value& value) {
                return value.variable == variable;
            });
        return found == values.cend() ? nullptr : &*found;
    };
    const auto appendPair = [](std::vector<std::shared_ptr<DRW_Variant>>& to,
                               const Value& value) {
        to.push_back(std::make_shared<DRW_Variant>(
            1070, static_cast<std::int32_t>(value.variable)));
        if (value.real) {
            to.push_back(std::make_shared<DRW_Variant>(
                1040, value.realValue));
        } else {
            to.push_back(std::make_shared<DRW_Variant>(
                1070, static_cast<std::int32_t>(value.integerValue)));
        }
    };
    const auto appendDstyle = [&values, &appendPair](
        std::vector<std::shared_ptr<DRW_Variant>>& to) {
        to.push_back(std::make_shared<DRW_Variant>(1000, std::string("DSTYLE")));
        to.push_back(std::make_shared<DRW_Variant>(1002, std::string("{")));
        for (const Value& value : values) {
            if (value.active)
                appendPair(to, value);
        }
        to.push_back(std::make_shared<DRW_Variant>(1002, std::string("}")));
    };

    output.clear();
    if (parseResult == DimensionDstyleProjectionResult::Absent
        && !hasActiveValue) {
        output = dimension.extData;
        return true;
    }

    const auto asciiEquals = [](const std::string& value,
                                const char* expected) {
        if (expected == nullptr || value.size() != std::strlen(expected))
            return false;
        for (std::size_t i = 0; i < value.size(); ++i) {
            if (dxfAsciiUpper(static_cast<unsigned char>(value[i]))
                != dxfAsciiUpper(
                    static_cast<unsigned char>(expected[i])))
                return false;
        }
        return true;
    };
    const auto isString = [](const DRW_Variant* value,
                             const char* expected) {
        return value != nullptr && value->type() == DRW_Variant::STRING
            && value->content.s != nullptr
            && *value->content.s == expected;
    };
    const auto isAsciiString = [&asciiEquals](const DRW_Variant* value,
                                              const char* expected) {
        return value != nullptr && value->type() == DRW_Variant::STRING
            && value->content.s != nullptr
            && asciiEquals(*value->content.s, expected);
    };
    const auto isKnownVariable = [&currentValue](int variable) {
        return currentValue(variable) != nullptr;
    };

    bool foundAcad = false;
    for (std::size_t app = 0; app < dimension.extData.size();) {
        const std::shared_ptr<DRW_Variant>& appId = dimension.extData[app];
        if (appId == nullptr || appId->code() != 1001) {
            output.push_back(appId);
            ++app;
            continue;
        }
        std::size_t appEnd = app + 1u;
        while (appEnd < dimension.extData.size()
               && dimension.extData[appEnd] != nullptr
               && dimension.extData[appEnd]->code() != 1001)
            ++appEnd;
        if (!isAsciiString(appId.get(), "ACAD")) {
            output.insert(output.end(), dimension.extData.begin() + app,
                          dimension.extData.begin() + appEnd);
            app = appEnd;
            continue;
        }

        foundAcad = true;
        std::size_t marker = appEnd;
        for (std::size_t i = app + 1u; i < appEnd; ++i) {
            if (dimension.extData[i] != nullptr
                && dimension.extData[i]->code() == 1000
                && isAsciiString(dimension.extData[i].get(), "DSTYLE")) {
                marker = i;
                break;
            }
        }
        if (marker == appEnd) {
            output.insert(output.end(), dimension.extData.begin() + app,
                          dimension.extData.begin() + appEnd);
            if (hasActiveValue)
                appendDstyle(output);
            app = appEnd;
            continue;
        }

        const std::size_t open = marker + 1u;
        std::size_t close = open + 1u;
        while (close < appEnd
               && !(dimension.extData[close] != nullptr
                    && dimension.extData[close]->code() == 1002))
            ++close;
        if (close >= appEnd
            || !isString(dimension.extData[open].get(), "{")
            || !isString(dimension.extData[close].get(), "}")) {
            return reject("dimension-dstyle-invalid-xdata",
                          "malformed DIMENSION ACAD/DSTYLE controls cannot be rewritten safely");
        }

        output.insert(output.end(), dimension.extData.begin() + app,
                      dimension.extData.begin() + open + 1u);
        std::set<int> seenVariables;
        for (std::size_t pair = open + 1u; pair < close;) {
            const DRW_Variant* key = dimension.extData[pair].get();
            if (pair + 1u >= close || key == nullptr
                || key->type() != DRW_Variant::INTEGER
                || key->code() != 1070) {
                return reject("dimension-dstyle-invalid-xdata",
                              "malformed DIMENSION ACAD/DSTYLE pairs cannot be rewritten safely");
            }
            const int variable = key->i_val();
            if (!isKnownVariable(variable)) {
                output.push_back(dimension.extData[pair]);
                output.push_back(dimension.extData[pair + 1u]);
                pair += 2u;
                continue;
            }

            seenVariables.insert(variable);
            const bool currentMatchesRaw = matchesExistingValue(variable);
            if (currentMatchesRaw) {
                output.push_back(dimension.extData[pair]);
                output.push_back(dimension.extData[pair + 1u]);
            } else if (const Value* value = currentValue(variable)) {
                if (value->active)
                    appendPair(output, *value);
            }
            pair += 2u;
        }
        for (const Value& value : values) {
            if (value.active && !seenVariables.count(value.variable))
                appendPair(output, value);
        }
        output.push_back(dimension.extData[close]);
        output.insert(output.end(), dimension.extData.begin() + close + 1u,
                      dimension.extData.begin() + appEnd);
        app = appEnd;
    }

    if (!foundAcad && hasActiveValue) {
        output.push_back(std::make_shared<DRW_Variant>(1001, std::string("ACAD")));
        appendDstyle(output);
    }
    const auto getPointer = [](const std::shared_ptr<DRW_Variant>& value) {
        return value.get();
    };
    if (!validateDxfXdataGroups(output, getPointer)) {
        return reject("dimension-dstyle-invalid-xdata",
                      "DIMENSION XDATA must have unique APPID groups and balanced controls");
    }
    return true;
}

bool dxfRW::processDimension() {
    DRW_DBG("dxfRW::processDimension");
    int code;
    DRW_Dimension dim;
    while (reader->readRec(&code)) {
        DRW_DBG(code); DRW_DBG("\n");
        if (0 == code) {
            if (setEntityBoundary(code) == DxfEntityBoundary::Error)
                return setError(DRW::BAD_READ_ENTITIES);
            DRW_DBG(nextentity); DRW_DBG("\n");
            if (!acceptEntityCallbackBoundary())
                return setError(DRW::BAD_READ_ENTITIES);
            // Autodesk stores per-entity DIMSTYLE overrides in ACAD/DSTYLE
            // XDATA. Project the modeled subset only after the whole subsection
            // validates; the original ordered extData remains untouched for
            // callers and later raw-preserving paths.
            DimensionDstyleValues dstyleValues;
            if (parseDimensionDstyleOverrides(dim, dstyleValues)
                == DimensionDstyleProjectionResult::Applied) {
                if (dstyleValues.hasTolPlus)
                    dim.tolPlus = dstyleValues.tolPlus;
                if (dstyleValues.hasTolMinus)
                    dim.tolMinus = dstyleValues.tolMinus;
                if (dstyleValues.hasGenTol)
                    dim.genTol = dstyleValues.genTol != 0;
                if (dstyleValues.hasLimGen)
                    dim.limGen = dstyleValues.limGen != 0;
                if (dstyleValues.hasTolScale)
                    dim.tolScale = dstyleValues.tolScale;
                if (dstyleValues.hasTolDecimals)
                    dim.tolDecimals = dstyleValues.tolDecimals;
                if (dstyleValues.hasAltTolDecimals)
                    dim.altTolDecimals = dstyleValues.altTolDecimals;
                if (dstyleValues.hasTextMove)
                    dim.textMove = dstyleValues.textMove;
                if (dstyleValues.hasTolAlign)
                    dim.tolAlign = dstyleValues.tolAlign;
                if (dstyleValues.hasTolZero)
                    dim.tolZero = dstyleValues.tolZero;
                if (dstyleValues.hasAltZero)
                    dim.altZero = dstyleValues.altZero;
                if (dstyleValues.hasAltTolZero)
                    dim.altTolZero = dstyleValues.altTolZero;
            }
            // DIMENSION group 2 is a semantic block name. The entity parser
            // is bound by the frozen AC1024 candidate contract and therefore
            // retains its raw getString() call; normalize at the callback
            // boundary using the active DXF code page instead.
            dim.setName(reader->toUtf8String(dim.getName(), 2));
            if (applyExt)
                dim.applyExtrusion();
            int type = dim.type & 0x0F;
        switch (type) {
            case 0: {
                DRW_DimLinear d(dim);
                iface->addDimLinear(&d);
                break;
            }
            case 1: {
                DRW_DimAligned d(dim);
                iface->addDimAlign(&d);
                break;
            }
            case 2: {
                DRW_DimAngular d(dim);
                iface->addDimAngular(&d);
                break;
            }
            case 3: {
                DRW_DimDiametric d(dim);
                iface->addDimDiametric(&d);
                break;
            }
            case 4: {
                DRW_DimRadial d(dim);
                iface->addDimRadial(&d);
                break;
            }
            case 5: {
                DRW_DimAngular3p d(dim);
                iface->addDimAngular3P(&d);
                break;
            }
            case 6: {
                DRW_DimOrdinate d(dim);
                iface->addDimOrdinate(&d);
                break; }
            }
            return true;  //found new entity or ENDSEC, terminate
        }

        if (!dim.parseCode(code, reader)) {
            return setError( DRW::BAD_CODE_PARSED);
        }
    }

    return setError(DRW::BAD_READ_ENTITIES);
}

bool dxfRW::processArcDimension() {
    DRW_DBG("dxfRW::processArcDimension");
    int code;
    DRW_DimArc d;
    while (reader->readRec(&code)) {
        DRW_DBG(code); DRW_DBG("\n");
        if (code == 0) {
            if (setEntityBoundary(code) == DxfEntityBoundary::Error)
                return setError(DRW::BAD_READ_ENTITIES);
            DRW_DBG(nextentity); DRW_DBG("\n");
            if (!acceptEntityCallbackBoundary())
                return setError(DRW::BAD_READ_ENTITIES);
            // See processDimension(): the frozen parser stores group 2 raw,
            // while the public callback contract carries UTF-8 model text.
            d.setName(reader->toUtf8String(d.getName(), 2));
            if (applyExt)
                d.applyExtrusion();
            iface->addDimArc(&d);
            return true;
        }
        if (!d.parseCode(code, reader))
            return setError(DRW::BAD_CODE_PARSED);
    }
    return setError(DRW::BAD_READ_ENTITIES);
}

bool dxfRW::processLargeRadialDimension() {
    DRW_DBG("dxfRW::processLargeRadialDimension");
    int code;
    DRW_DimLargeRadial d;
    while (reader->readRec(&code)) {
        DRW_DBG(code); DRW_DBG("\n");
        if (code == 0) {
            if (setEntityBoundary(code) == DxfEntityBoundary::Error)
                return setError(DRW::BAD_READ_ENTITIES);
            DRW_DBG(nextentity); DRW_DBG("\n");
            if (!acceptEntityCallbackBoundary())
                return setError(DRW::BAD_READ_ENTITIES);
            // See processDimension(): preserve the callback's UTF-8 semantic
            // string contract without rebinding the frozen parser source.
            d.setName(reader->toUtf8String(d.getName(), 2));
            if (applyExt)
                d.applyExtrusion();
            iface->addDimRadial(&d);
            return true;
        }
        if (!d.parseCode(code, reader))
            return setError(DRW::BAD_CODE_PARSED);
    }
    return setError(DRW::BAD_READ_ENTITIES);
}

bool dxfRW::processLeader() {
    DRW_DBG("dxfRW::processLeader");
    int code;
    DRW_Leader leader;
    while (reader->readRec(&code)) {
        DRW_DBG(code); DRW_DBG("\n");
        if (0 == code) {
            if (setEntityBoundary(code) == DxfEntityBoundary::Error)
                return setError(DRW::BAD_READ_ENTITIES);
            DRW_DBG(nextentity); DRW_DBG("\n");
            if (!acceptEntityCallbackBoundary())
                return setError(DRW::BAD_READ_ENTITIES);
            if (!leader.validateDxf())
                return setError(DRW::BAD_CODE_PARSED);
            iface->addLeader(&leader);
            return true;  //found new entity or ENDSEC, terminate
        }

        if (!leader.parseCode(code, reader)) {
            return setError( DRW::BAD_CODE_PARSED);
}
    }

    return setError(DRW::BAD_READ_ENTITIES);
}

void dxfRW::resetDxfViewStyleNameResolution() {
    m_dxfViewStyleRootObserved = false;
    m_detailViewStyleNameRoute = DxfViewStyleNameRoute{};
    m_sectionViewStyleNameRoute = DxfViewStyleNameRoute{};
    m_pendingDxfViewStyleNames.clear();
}

void dxfRW::observeDxfViewStyleRoot(const DRW_Dictionary& dictionary) {
    m_dxfViewStyleRootObserved = true;
    m_detailViewStyleNameRoute = DxfViewStyleNameRoute{};
    m_sectionViewStyleNameRoute = DxfViewStyleNameRoute{};

    const auto configure = [&dictionary](const char* rootKey,
                                          DxfViewStyleNameRoute& route) {
        route.rootHandle = dictionary.handle;
        route.state = DxfViewStyleNameState::Missing;
        std::uint32_t childHandle = DRW::NoHandle;
        std::size_t matches = 0;
        for (const DRW_Dictionary::Entry& entry : dictionary.m_entries) {
            if (dxfSymbolNameKey(entry.m_name) != rootKey)
                continue;
            ++matches;
            childHandle = entry.m_handle;
        }
        if (matches == 1u && dictionary.handle != 0
            && dictionary.handle != DRW::NoHandle
            && childHandle != 0 && childHandle != DRW::NoHandle) {
            route.childHandle = childHandle;
            route.state = DxfViewStyleNameState::AwaitingDictionary;
        } else if (matches != 0u) {
            route.state = DxfViewStyleNameState::Invalid;
        }
    };

    configure("ACAD_DETAILVIEWSTYLE", m_detailViewStyleNameRoute);
    configure("ACAD_SECTIONVIEWSTYLE", m_sectionViewStyleNameRoute);
    if (m_detailViewStyleNameRoute.state
            == DxfViewStyleNameState::AwaitingDictionary
        && m_sectionViewStyleNameRoute.state
            == DxfViewStyleNameState::AwaitingDictionary
        && m_detailViewStyleNameRoute.childHandle
            == m_sectionViewStyleNameRoute.childHandle) {
        m_detailViewStyleNameRoute.state = DxfViewStyleNameState::Invalid;
        m_sectionViewStyleNameRoute.state = DxfViewStyleNameState::Invalid;
    }
}

bool dxfRW::observeDxfViewStyleDictionary(DRW_Dictionary&& dictionary) {
    const auto observe = [&dictionary](DxfViewStyleNameRoute& route) {
        if (route.state != DxfViewStyleNameState::AwaitingDictionary
            || dictionary.handle != route.childHandle)
            return true;
        if (dictionary.parentHandle != route.rootHandle) {
            route.state = DxfViewStyleNameState::Invalid;
            return true;
        }

        route.entries = std::move(dictionary.m_entries);
        route.entryIndexByHandle.clear();
        route.ambiguousHandles.clear();
        std::vector<std::size_t> byName;
        try {
            byName.resize(route.entries.size());
            for (std::size_t index = 0; index < byName.size(); ++index)
                byName[index] = index;
            const auto lessName = [&route](std::size_t lhsIndex,
                                           std::size_t rhsIndex) {
                const std::string& lhs =
                    route.entries[lhsIndex].m_name;
                const std::string& rhs =
                    route.entries[rhsIndex].m_name;
                const std::size_t shared = std::min(lhs.size(), rhs.size());
                for (std::size_t index = 0; index < shared; ++index) {
                    const int left = dxfAsciiUpper(
                        static_cast<unsigned char>(lhs[index]));
                    const int right = dxfAsciiUpper(
                        static_cast<unsigned char>(rhs[index]));
                    if (left != right)
                        return left < right;
                }
                return lhs.size() < rhs.size();
            };
            std::sort(byName.begin(), byName.end(), lessName);
            for (std::size_t index = 1; index < byName.size(); ++index) {
                const std::size_t previous = byName[index - 1u];
                const std::size_t current = byName[index];
                if (lessName(previous, current)
                    || lessName(current, previous))
                    continue;
                route.ambiguousHandles.insert(
                    route.entries[previous].m_handle);
                route.ambiguousHandles.insert(
                    route.entries[current].m_handle);
            }

            route.entryIndexByHandle.reserve(route.entries.size());
            for (std::size_t index = 0; index < route.entries.size(); ++index) {
                const std::uint32_t handle = route.entries[index].m_handle;
                if (route.ambiguousHandles.count(handle) != 0)
                    continue;
                const auto inserted = route.entryIndexByHandle.emplace(
                    handle, index);
                if (!inserted.second) {
                    route.entryIndexByHandle.erase(handle);
                    route.ambiguousHandles.insert(handle);
                }
            }
        } catch (...) {
            route.entries.clear();
            route.entryIndexByHandle.clear();
            route.ambiguousHandles.clear();
            route.state = DxfViewStyleNameState::Invalid;
            return false;
        }
        route.state = DxfViewStyleNameState::Ready;
        return true;
    };

    return observe(m_detailViewStyleNameRoute)
        && observe(m_sectionViewStyleNameRoute);
}

bool dxfRW::resolveDxfViewStyleName(bool sectionStyle,
                                    std::uint32_t handle,
                                    std::uint32_t parentHandle,
                                    std::string& name) const {
    name.clear();
    const DxfViewStyleNameRoute& route = sectionStyle
        ? m_sectionViewStyleNameRoute : m_detailViewStyleNameRoute;
    if (route.state == DxfViewStyleNameState::NotSeen)
        return m_dxfViewStyleRootObserved;
    if (route.state == DxfViewStyleNameState::AwaitingDictionary
        && parentHandle == route.childHandle)
        return false;
    if (route.state != DxfViewStyleNameState::Ready
        || parentHandle != route.childHandle
        || route.ambiguousHandles.count(handle) != 0)
        return true;
    const auto found = route.entryIndexByHandle.find(handle);
    if (found == route.entryIndexByHandle.end()
        || found->second >= route.entries.size())
        return true;
    name = route.entries[found->second].m_name;
    return true;
}

bool dxfRW::flushPendingDxfViewStyleNames(bool force) {
    while (!m_pendingDxfViewStyleNames.empty()) {
        PendingDxfViewStyleName& pending =
            m_pendingDxfViewStyleNames.front();
        std::string name;
        const bool ready = resolveDxfViewStyleName(
            pending.sectionStyle, pending.handle, pending.parentHandle, name);
        if (!ready && !force)
            break;
        pending.publish(ready ? name : std::string{});
        m_pendingDxfViewStyleNames.pop_front();
    }
    return true;
}

bool dxfRW::publishOrQueueDxfViewStyleName(
        bool sectionStyle, std::uint32_t handle, std::uint32_t parentHandle,
        std::function<void(const std::string&)> publish) {
    if (!publish)
        return false;
    if (m_pendingDxfViewStyleNames.empty()) {
        std::string name;
        if (resolveDxfViewStyleName(sectionStyle, handle, parentHandle, name)) {
            publish(name);
            return true;
        }
    }
    if (m_pendingDxfViewStyleNames.size() >= DRW_Dictionary::kMaxEntries) {
        recordOperationDiagnostic(
            DRW::OperationPhase::Validation,
            DRW::OperationCause::ResourceLimit,
            "dxf-view-style-name-pending-limit",
            "pending ModelDocViewStyle name associations exceeded the record limit");
        return setError(DRW::BAD_CODE_PARSED);
    }
    try {
        m_pendingDxfViewStyleNames.push_back({
            sectionStyle, handle, parentHandle, std::move(publish)});
    } catch (...) {
        return setError(DRW::BAD_CODE_PARSED);
    }
    return flushPendingDxfViewStyleNames(false);
}

bool dxfRW::processObjects() {
    DRW_DBG("dxfRW::processObjects\n");
    //"First DICTIONARY in this section" is one of the two tests that identify
    //the root, so it is scoped to the section, not to the file.
    m_objectsRootPositionPassed = false;
    resetDxfViewStyleNameResolution();
    int code;
    if (!reader->readRec(&code)) {
        return setError(DRW::BAD_READ_OBJECTS); //first record in objects must be 0
    }

    const DxfEntityBoundary firstBoundary = setEntityBoundary(code);
    if (firstBoundary == DxfEntityBoundary::Error
        || firstBoundary == DxfEntityBoundary::EndBlock) {
        return setError(DRW::BAD_READ_OBJECTS);
    }
    m_objectsRootPositionPassed = firstBoundary != DxfEntityBoundary::NextEntity
        || dxfSymbolNameKey(nextentity) != "DICTIONARY";
    if (m_objectsRootPositionPassed) {
        m_dxfViewStyleRootObserved = true;
        m_detailViewStyleNameRoute.state = DxfViewStyleNameState::Missing;
        m_sectionViewStyleNameRoute.state = DxfViewStyleNameState::Missing;
    }
    while (true) {
        const DxfEntityBoundary boundary = classifyEntityBoundary();
        if (boundary == DxfEntityBoundary::EndSection) {
            flushPendingDxfViewStyleNames(true);
            return true;
        }
        if (boundary == DxfEntityBoundary::Error
            || boundary == DxfEntityBoundary::EndBlock) {
            return setError(DRW::BAD_READ_OBJECTS);
        }

        const std::string normalizedEntity = dxfSymbolNameKey(nextentity);
        bool processed {false};
        if (normalizedEntity == "ACDBDETAILVIEWSTYLE"
            || normalizedEntity == "DETAILVIEWSTYLE") {
            processed = processDetailViewStyle();
        }
        else if (normalizedEntity == "ACDBSECTIONVIEWSTYLE"
                 || normalizedEntity == "SECTIONVIEWSTYLE") {
            processed = processSectionViewStyle();
        }
        else if (normalizedEntity == "BREAKDATA") {
            processed = processBreakData();
        }
        else if (normalizedEntity == "BREAKPOINTREF") {
            processed = processBreakPointRef();
        }
        else if (normalizedEntity == "IMAGEDEF") {
            processed = processImageDef();
        }
        else if (normalizedEntity == "PDFDEFINITION"
                 || normalizedEntity == "ACDBPDFDEFINITION"
                 || normalizedEntity == "DGNDEFINITION"
                 || normalizedEntity == "ACDBDGNDEFINITION"
                 || normalizedEntity == "DWFDEFINITION"
                 || normalizedEntity == "ACDBDWFDEFINITION") {
            processed = processUnderlayDefinition();
        }
        else if (normalizedEntity == "PLOTSETTINGS") {
            processed = processPlotSettings();
        }
        else if (normalizedEntity == "GROUP") {
            processed = processGroup();
        }
        else if (normalizedEntity == "LIGHTLIST"
                 || normalizedEntity == "ACDBLIGHTLIST") {
            processed = processLightList();
        }
        else if (normalizedEntity == "DATALINK") {
            processed = processDataLink();
        }
        else if (normalizedEntity == "GEOMAPIMAGE"
                 || normalizedEntity == "ACDBGEOMAPIMAGE") {
            processed = processGeoMapImage();
        }
        else if (normalizedEntity == "LAYERFILTER"
                 || normalizedEntity == "LAYER_FILTER") {
            processed = processLayerFilter();
        }
        else if (normalizedEntity == "DICTIONARY") {
            processed = processDictionary();
        }
        else if (normalizedEntity == "SCALE") {
            processed = processScale();
        }
        else if (normalizedEntity == "MLINESTYLE") {
            processed = processMLineStyle();
        }
        else if (normalizedEntity == "DICTIONARYVAR") {
            processed = processDictionaryVar();
        }
        else if (normalizedEntity == "XRECORD") {
            processed = processXRecord();
        }
        else if (normalizedEntity == "ACDBDICTIONARYWDFLT"
                 || normalizedEntity == "DICTIONARYWDFLT") {
            processed = processDictionaryWithDefault();
        }
        else if (normalizedEntity == "RASTERVARIABLES"
                 || normalizedEntity == "ACDBRASTERVARIABLES") {
            processed = processRasterVariables();
        }
        else if (normalizedEntity == "FIELD"
                 || normalizedEntity == "ACDBFIELD"
                 || normalizedEntity == "ACAD_FIELD") {
            processed = processField();
        }
        else if (normalizedEntity == "FIELDLIST"
                 || normalizedEntity == "ACDBFIELDLIST") {
            processed = processFieldList();
        }
        else if (normalizedEntity == "SUN"
                 || normalizedEntity == "ACDBSUN") {
            processed = processSun();
        }
        else if (normalizedEntity == "LAYOUT") {
            processed = processLayout();
        }
        else if (normalizedEntity == "WIPEOUTVARIABLES"
                 || normalizedEntity == "ACDBWIPEOUTVARIABLES") {
            processed = processWipeoutVariables();
        }
        else if (normalizedEntity == "MATERIAL") {
            processed = processMaterial();
        }
        else if (normalizedEntity == "DBCOLOR"
                 || normalizedEntity == "ACDBCOLOR") {
            processed = processDbColor();
        }
        else if (normalizedEntity == "GEODATA"
                 || normalizedEntity == "ACDBGEODATA") {
            processed = processGeoData();
        }
        else if (normalizedEntity == "INDEX"
                 || normalizedEntity == "ACDBINDEX") {
            processed = processIndex();
        }
        else if (normalizedEntity == "LAYER_INDEX"
                 || normalizedEntity == "LAYERINDEX"
                 || normalizedEntity == "ACDBLAYERINDEX") {
            processed = processLayerIndex();
        }
        else if (normalizedEntity == "SPATIAL_INDEX"
                 || normalizedEntity == "SPATIALINDEX"
                 || normalizedEntity == "ACDBSPATIALINDEX") {
            processed = processSpatialIndex();
        }
        else if (normalizedEntity == "IDBUFFER"
                 || normalizedEntity == "ACDBIDBUFFER") {
            processed = processIDBuffer();
        }
        else if (normalizedEntity == "VISUALSTYLE"
                 || normalizedEntity == "ACDBVISUALSTYLE"
                 || normalizedEntity == "ACDB_VISUALSTYLE_CLASS") {
            processed = processVisualStyle();
        }
        else if (normalizedEntity == "IMAGEDEF_REACTOR") {
            processed = processImageDefReactor();
        }
        else if (normalizedEntity == "SPATIAL_FILTER"
                 || normalizedEntity == "SPATIALFILTER") {
            processed = processSpatialFilter();
        }
        else if (normalizedEntity == "TABLESTYLE") {
            processed = processTableStyle();
        }
        else if (normalizedEntity == "CELLSTYLEMAP") {
            processed = processCellStyleMap();
        }
        else if (normalizedEntity == "DATATABLE"
                 || normalizedEntity == "ACDBDATATABLE") {
            processed = processDataTable();
        }
        else if (normalizedEntity == "MLEADERSTYLE") {
            processed = processMLeaderStyle();
        }
        else if (normalizedEntity == "SORTENTSTABLE") {
            processed = processSortEntsTable();
        }
        else if (normalizedEntity == "DIMASSOC") {
            processed = processDimAssoc();
        }
        else if (normalizedEntity == "PERSISTENTSUBENTITYMANAGER"
                 || normalizedEntity == "PERSUBENTMGR"
                 || normalizedEntity == "ACDBPERSSUBENTMANAGER"
                 || normalizedEntity.rfind("ACDBASSOC", 0) == 0
                 || normalizedEntity.rfind("ASSOC", 0) == 0) {
            processed = processAssociativeObject();
        }
        else if (normalizedEntity != "ACDB_BLOCKREPRESENTATION_DATA"
                 && DRW_DynamicBlockObject::isDynamicBlockRecName(
                     normalizedEntity)) {
            processed = processDynamicBlockObject();
        }
        else if (normalizedEntity.rfind("ACSH_", 0) == 0
                 || normalizedEntity == "ACDBHISTORYITEM"
                 || normalizedEntity == "HISTORYNODE") {
            processed = processAcShHistoryObject();
        }
        else if (normalizedEntity == "EVALUATION_GRAPH"
                 || normalizedEntity == "EVALUATIONGRAPH"
                 || normalizedEntity == "ACDBEVALGRAPH"
                 || normalizedEntity == "ACAD_EVALUATION_GRAPH") {
            processed = processEvaluationGraph();
        }
        else if (normalizedEntity
                 == "ACDB_BLOCKREPRESENTATION_DATA") {
            processed = processBlockRepresentationData();
        }
        else if (normalizedEntity == "SOLIDBACKGROUND"
                 || normalizedEntity == "SOLID_BACKGROUND"
                 || normalizedEntity == "GRADIENTBACKGROUND"
                 || normalizedEntity == "GRADIENT_BACKGROUND"
                 || normalizedEntity == "GROUNDPLANEBACKGROUND"
                 || normalizedEntity == "GROUND_PLANE_BACKGROUND"
                 || normalizedEntity == "IMAGEBACKGROUND"
                 || normalizedEntity == "IMAGE_BACKGROUND"
                 || normalizedEntity == "IBLBACKGROUND"
                 || normalizedEntity == "IBL_BACKGROUND"
                 || normalizedEntity == "SKYLIGHTBACKGROUND"
                 || normalizedEntity == "SKYLIGHT_BACKGROUND") {
            processed = processBackground();
        }
        else if (normalizedEntity == "POINTCLOUDDEFINITION"
                 || normalizedEntity == "ACDBPOINTCLOUDDEF"
                 || normalizedEntity == "POINTCLOUDDEFINITIONEX"
                 || normalizedEntity == "ACDBPOINTCLOUDDEFEX"
                 || normalizedEntity == "POINTCLOUDDEFREACTOR"
                 || normalizedEntity == "ACDBPOINTCLOUDDEFREACTOR"
                 || normalizedEntity == "POINTCLOUDDEFREACTOREX"
                 || normalizedEntity == "ACDBPOINTCLOUDDEFREACTOREX") {
            processed = processPointCloudDef();
        }
        else if (normalizedEntity == "NAVISWORKSMODELDEF") {
            processed = processNavisworksModelDef();
        }
        else if (normalizedEntity == "POINTCLOUDCOLORMAP"
                 || normalizedEntity == "ACDBPOINTCLOUDCOLORMAP") {
            processed = processPointCloudColorMap();
        }
        else if (normalizedEntity == "SUNSTUDY"
                 || normalizedEntity == "ACDBSUNSTUDY") {
            processed = processSunStudy();
        }
        else if (normalizedEntity == "MOTIONPATH"
                 || normalizedEntity == "ACDBMOTIONPATH") {
            processed = processMotionPath();
        }
        else if (normalizedEntity == "CURVEPATH"
                 || normalizedEntity == "ACDBCURVEPATH") {
            processed = processCurvePath();
        }
        else if (normalizedEntity == "POINTPATH"
                 || normalizedEntity == "ACDBPOINTPATH") {
            processed = processPointPath();
        }
        else if (normalizedEntity == "TVDEVICEPROPERTIES"
                 || normalizedEntity == "ACDBTVDEVICEPROPERTIES") {
            processed = processTvDeviceProperties();
        }
        else if (normalizedEntity == "CSACDOCUMENTOPTIONS") {
            processed = processCsacDocumentOptions();
        }
        else if (normalizedEntity == "OBJECT_PTR"
                 || normalizedEntity == "OBJECTPTR"
                 || normalizedEntity == "ACDBOBJECTPTR") {
            processed = processObjectPtr();
        }
        else if (normalizedEntity == "PARTIAL_VIEWING_INDEX"
                 || normalizedEntity == "PARTIALVIEWINGINDEX"
                 || normalizedEntity == "ACDBPARTIALVIEWINGINDEX") {
            processed = processPartialViewingIndex();
        }
        else if (normalizedEntity == "RENDERSETTINGS"
                 || normalizedEntity == "ACDBRENDERSETTINGS"
                 || normalizedEntity == "RENDERGLOBAL"
                 || normalizedEntity == "ACDBRENDERGLOBAL"
                 || normalizedEntity == "RENDERENVIRONMENT"
                 || normalizedEntity == "ACDBRENDERENVIRONMENT"
                 || normalizedEntity == "RENDERENTRY"
                 || normalizedEntity == "ACDBRENDERENTRY"
                 || normalizedEntity == "RAPIDRTRENDERSETTINGS"
                 || normalizedEntity == "ACDBRAPIDRTRENDERSETTINGS"
                 || normalizedEntity == "MENTALRAYRENDERSETTINGS"
                 || normalizedEntity == "ACDBMENTALRAYRENDERSETTINGS") {
            processed = processRenderSettings();
        }
        else if (normalizedEntity == "SECTIONMANAGER"
                 || normalizedEntity == "ACDBSECTIONMANAGER"
                 || normalizedEntity == "SECTION_MANAGER"
                 || normalizedEntity == "SECTIONSETTINGS"
                 || normalizedEntity == "ACDBSECTIONSETTINGS"
                 || normalizedEntity == "SECTION_SETTINGS") {
            processed = processSection();
        }
        else if (normalizedEntity == "ACAD_PROXY_OBJECT") {
            processed = processProxyObject();
        }
        else if (normalizedEntity == "ACDBPLACEHOLDER") {
            // Placeholder has a deliberate raw adapter/output route even
            // though no typed parser is needed for its bounded shell.
            processed = processRawObject(false);
        }
        else {
            //Slice A1: never silently drop an unmodeled object — capture its
            //group codes verbatim for lossless re-emit instead of skipping.
            processed = processRawObject(true);
        }
        if (!processed)
            return error == DRW::BAD_NONE
                ? setError(DRW::BAD_READ_OBJECTS)
                : false;

        const DxfEntityBoundary nextBoundary = classifyEntityBoundary();
        if (nextBoundary == DxfEntityBoundary::EndSection) {
            flushPendingDxfViewStyleNames(true);
            return true;
        }
        if (nextBoundary == DxfEntityBoundary::Error
            || nextBoundary == DxfEntityBoundary::EndBlock) {
            return setError(DRW::BAD_READ_OBJECTS);
        }
    }

}

bool dxfRW::processAssociativeObject() {
    DRW_DBG("dxfRW::processAssociativeObject");
    int code;
    DRW_AssociativeObject data;
    try {
        if (!retainDxfReadBytes(data.m_dxfRetainedStringLease,
                                reader->retainedByteBudget(),
                                nextentity.size()))
            return setError(DRW::BAD_CODE_PARSED);
        data.m_recordName = nextentity;
    } catch (...) {
        return setError(DRW::BAD_CODE_PARSED);
    }
    DRW_RawDxfObject raw;
    if (!copyRawDxfCarrierName(raw, nextentity))
        return setError(DRW::BAD_CODE_PARSED);

    while (reader->readRec(&code)) {
        if (code == 0) {
            const DxfEntityBoundary boundary = setEntityBoundary(code);
            if (boundary == DxfEntityBoundary::Error
                || boundary == DxfEntityBoundary::EndBlock) {
                return setError(DRW::BAD_READ_OBJECTS);
            }
            if (!validateCapturedRawDxfObject(raw, binFile, reader->classifierProfile()))
                return setError(DRW::BAD_CODE_PARSED);
            iface->addAssociativeObject(data);
            iface->addRawDxfObject(raw);
            return true;
        }
        if (code == 102) {
            if (!captureRawDxfApplicationGroup(raw, data))
                return setError(DRW::BAD_CODE_PARSED);
            continue;
        }
        if (!captureAndParseRawDxfGroup(raw, code, data))
            return setError(DRW::BAD_CODE_PARSED);
    }
    return setError(DRW::BAD_READ_OBJECTS);
}
