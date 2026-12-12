#line 16991 "tests/hardening_tests.cpp"
namespace {
void testDxfTextValueOwnerBudget(TestContext& t) {
    class TextParseProbe final : public DRW_Text {
    public:
        using DRW_Text::parseCode;
        using DRW_Text::resetDwgState;
    };
    class ArcTextParseProbe final : public DRW_ArcAlignedText {
    public:
        using DRW_ArcAlignedText::parseCode;
        using DRW_ArcAlignedText::resetDwgState;
    };
    class RTextParseProbe final : public DRW_RText {
    public:
        using DRW_RText::parseCode;
        using DRW_Text::resetDwgState;
    };
    class AttribParseProbe final : public DRW_Attrib {
    public:
        using DRW_Attrib::parseCode;
        using DRW_Attrib::resetAttribDwgState;
    };
    const auto parse = [](auto& entity, const std::string& source,
                          const std::shared_ptr<DxfReadRetainedBudget>& budget) {
        std::istringstream input(source);
        std::unique_ptr<dxfReader> reader =
            std::make_unique<dxfReaderAscii>(&input);
        reader->setRetainedByteBudget(budget);
        int code = 0;
        while (reader->readRec(&code)) {
            if (!entity.parseCode(code, reader))
                return false;
        }
        return true;
    };
    const std::string source = "1\nOLD\n1\nTEXT\n";
    {
        auto budget = std::make_shared<DxfReadRetainedBudget>(31u);
        TextParseProbe text;
        const bool parsed = parse(text, source, budget);
        t.expect(parsed && text.text == "TEXT" && budget->used() == 4u,
                 "TEXT group-1 replacement fits its exact peak and retains only the live value");
        TextParseProbe copy(text);
        TextParseProbe assigned;
        assigned = text;
        text.resetDwgState();
        t.expect(budget->used() == 4u && copy.text == "TEXT"
                     && assigned.text == "TEXT",
                 "copied TEXT values keep the shared retained-text charge after source reset");
        copy.resetDwgState();
        t.expect(budget->used() == 4u,
                 "assignment copy keeps the TEXT value charge after sibling reset");
        assigned.resetDwgState();
        t.expect(budget->used() == 0u,
                 "final TEXT value reset releases the retained-text lease");
    }
    {
        auto budget = std::make_shared<DxfReadRetainedBudget>(30u);
        TextParseProbe text;
        const bool parsed = parse(text, source, budget);
        t.expect(!parsed,
                 "one-byte-under TEXT replacement is rejected");
        t.expect(budget->exceeded(),
                 "one-byte-under TEXT replacement latches the quota failure");
        t.expect(text.text == "OLD" && budget->used() == 3u,
                 "one-byte-under TEXT replacement preserves its prior value and charge");
        text.resetDwgState();
        t.expect(budget->used() == 0u,
                 "rejected TEXT replacement releases its surviving lease on reset");
    }
    {
        auto budget = std::make_shared<DxfReadRetainedBudget>(31u);
        ArcTextParseProbe text;
        const bool parsed = parse(text, source, budget);
        t.expect(parsed && text.text == "TEXT" && budget->used() == 4u,
                 "ARCALIGNEDTEXT's direct group-1 path retains text with the inherited owner");
        text.resetDwgState();
        t.expect(budget->used() == 0u,
                 "ARCALIGNEDTEXT reset releases its inherited retained-text lease");
    }
    {
        auto budget = std::make_shared<DxfReadRetainedBudget>(31u);
        RTextParseProbe text;
        const bool parsed = parse(text, source, budget);
        t.expect(parsed && text.text == "TEXT" && budget->used() == 4u,
                 "RTEXT's inherited group-1 path retains its projected text value");
        text.resetDwgState();
        t.expect(budget->used() == 0u,
                 "RTEXT reset releases its inherited retained-text lease");
    }
    {
        auto budget = std::make_shared<DxfReadRetainedBudget>(31u);
        AttribParseProbe attribute;
        const bool parsed = parse(attribute, source, budget);
        t.expect(parsed && attribute.text == "TEXT" && budget->used() == 4u,
                 "single-line ATTRIB delegates group-1 ownership to DRW_Text");
        attribute.resetAttribDwgState();
        t.expect(budget->used() == 0u,
                 "ATTRIB reset releases its inherited retained-text lease");
    }
}

void testDxfArcAlignedFontOwnerBudget(TestContext& t) {
    class ArcTextParseProbe final : public DRW_ArcAlignedText {
    public:
        using DRW_ArcAlignedText::parseCode;
        using DRW_ArcAlignedText::resetDwgState;
    };
    const auto parse = [](ArcTextParseProbe& entity, const std::string& source,
                          const std::shared_ptr<DxfReadRetainedBudget>& budget) {
        std::istringstream input(source);
        std::unique_ptr<dxfReader> reader =
            std::make_unique<dxfReaderAscii>(&input);
        reader->setRetainedByteBudget(budget);
        int code = 0;
        while (reader->readRec(&code)) {
            if (!entity.parseCode(code, reader))
                return false;
        }
        return true;
    };
    {
        const std::string source = "2\nOLD\n2\nFONT\n";
        auto budget = std::make_shared<DxfReadRetainedBudget>(31u);
        ArcTextParseProbe text;
        t.expect(parse(text, source, budget) && text.m_fontName == "FONT"
                     && budget->used() == 4u,
                 "ARCALIGNEDTEXT code-2 font replacement fits its exact peak");
        ArcTextParseProbe copy(text);
        ArcTextParseProbe assigned;
        assigned = text;
        text.resetDwgState();
        t.expect(budget->used() == 4u && copy.m_fontName == "FONT"
                     && assigned.m_fontName == "FONT",
                 "ARCALIGNEDTEXT font-name copy/assignment preserve the shared lease");
        copy.resetDwgState();
        assigned.resetDwgState();
        t.expect(budget->used() == 0u,
                 "last copied ARCALIGNEDTEXT font owner releases its charge");
    }
    {
        const std::string source = "2\nOLD\n2\nFONT\n";
        auto budget = std::make_shared<DxfReadRetainedBudget>(30u);
        ArcTextParseProbe text;
        t.expect(!parse(text, source, budget) && budget->exceeded()
                     && text.m_fontName == "OLD" && budget->used() == 3u,
                 "one-byte-under font replacement preserves the previous font name");
        text.resetDwgState();
        t.expect(budget->used() == 0u,
                 "rejected font replacement releases its retained lease on reset");
    }
    {
        const std::string source = "3\nOLD\n3\nBIGF\n";
        auto budget = std::make_shared<DxfReadRetainedBudget>(31u);
        ArcTextParseProbe text;
        t.expect(parse(text, source, budget) && text.m_bigFontName == "BIGF"
                     && budget->used() == 4u,
                 "ARCALIGNEDTEXT code-3 big-font replacement fits its exact peak");
        text.resetDwgState();
        t.expect(budget->used() == 0u,
                 "ARCALIGNEDTEXT reset releases the retained big-font name");
    }
}

void testDxfArcAlignedD2TRetentionBudget(TestContext& t) {
    class ArcTextParseProbe final : public DRW_ArcAlignedText {
    public:
        using DRW_ArcAlignedText::parseCode;
        using DRW_ArcAlignedText::resetDwgState;
    };
    const auto parse = [](ArcTextParseProbe& entity, const std::string& source,
                          const std::shared_ptr<DxfReadRetainedBudget>& budget) {
        std::istringstream input(source);
        std::unique_ptr<dxfReader> reader =
            std::make_unique<dxfReaderAscii>(&input);
        reader->setRetainedByteBudget(budget);
        int code = 0;
        while (reader->readRec(&code)) {
            if (!entity.parseCode(code, reader))
                return false;
        }
        return true;
    };
    const std::string replacement = "42\n1\n42\n2.5\n";
    {
        auto budget = std::make_shared<DxfReadRetainedBudget>(31u);
        ArcTextParseProbe text;
        t.expect(parse(text, replacement, budget)
                     && text.m_textSize == "2.5" && budget->used() == 3u,
                 "ARCALIGNEDTEXT text-size D2T replacement fits the exact preformatted-output peak");
        ArcTextParseProbe copy(text);
        ArcTextParseProbe assigned;
        assigned = text;
        text.resetDwgState();
        t.expect(budget->used() == 3u && copy.m_textSize == "2.5"
                     && assigned.m_textSize == "2.5",
                 "D2T text-size copy and assignment preserve the retained value through reset");
        copy.resetDwgState();
        assigned.resetDwgState();
        t.expect(budget->used() == 0u,
                 "final D2T text-size owner reset releases the retained lease");
    }
    {
        auto budget = std::make_shared<DxfReadRetainedBudget>(30u);
        ArcTextParseProbe text;
        t.expect(!parse(text, replacement, budget) && budget->exceeded()
                     && text.m_textSize == "1" && budget->used() == 1u,
                 "one-byte-under D2T replacement rejects before formatting and preserves the prior field");
        text.resetDwgState();
        t.expect(budget->used() == 0u,
                 "rejected D2T replacement releases its previous field lease on reset");
    }
    {
        const std::string source =
            "41\n1.25\n42\n2.5\n43\n-0.75\n44\n0\n"
            "45\n123456.789\n46\n-1.7976931348623157e308\n";
        auto budget = std::make_shared<DxfReadRetainedBudget>(1024u);
        ArcTextParseProbe text;
        t.expect(parse(text, source, budget)
                     && text.m_xScale == "1.25"
                     && text.m_textSize == "2.5"
                     && text.m_charSpacing == "-0.75"
                     && text.m_offsetFromArc == "0"
                     && text.m_rightOffset == "123456.789"
                     && text.m_leftOffset == "-1.7976931348623157e+308"
                     && budget->used() == 47u,
                 "all six bounded D2T fields retain their canonical formatted values, including maximum exponent");
        text.resetDwgState();
        t.expect(budget->used() == 0u,
                 "ARCALIGNEDTEXT reset releases every D2T field lease");
    }
}

void testDxfAttribTagOwnerBudget(TestContext& t) {
    class AttribParseProbe final : public DRW_Attrib {
    public:
        using DRW_Attrib::parseCode;
        using DRW_Attrib::resetAttribDwgState;
    };
    class AttdefParseProbe final : public DRW_Attdef {
    public:
        using DRW_Attdef::parseCode;
        using DRW_Attrib::resetAttribDwgState;
    };

    const std::string source = "2\nOLD\n2\nTAG\n";
    {
        auto budget = std::make_shared<DxfReadRetainedBudget>(24u);
        AttribParseProbe attribute;
        bool parsed = true;
        {
            std::istringstream input(source);
            std::unique_ptr<dxfReader> reader =
                std::make_unique<dxfReaderAscii>(&input);
            reader->setRetainedByteBudget(budget);
            int code = 0;
            while (reader->readRec(&code)) {
                if (!attribute.parseCode(code, reader)) {
                    parsed = false;
                    break;
                }
            }
        }
        t.expect(parsed && attribute.tag == "TAG" && budget->used() == 3u,
                 "ATTRIB tag replacement fits the exact peak and retains only the live tag");
        AttribParseProbe copy(attribute);
        AttribParseProbe assigned;
        assigned = attribute;
        attribute.resetAttribDwgState();
        t.expect(budget->used() == 3u && copy.tag == "TAG"
                     && assigned.tag == "TAG",
                 "ATTRIB copy construction and assignment preserve the source-read tag lease");
        copy.resetAttribDwgState();
        t.expect(budget->used() == 3u,
                 "ATTRIB assignment copy keeps the shared tag lease after sibling reset");
        assigned.resetAttribDwgState();
        t.expect(budget->used() == 0u,
                 "final ATTRIB copy reset releases the tag lease");
    }
    {
        auto budget = std::make_shared<DxfReadRetainedBudget>(23u);
        AttribParseProbe attribute;
        bool parsed = true;
        {
            std::istringstream input(source);
            std::unique_ptr<dxfReader> reader =
                std::make_unique<dxfReaderAscii>(&input);
            reader->setRetainedByteBudget(budget);
            int code = 0;
            while (reader->readRec(&code)) {
                if (!attribute.parseCode(code, reader)) {
                    parsed = false;
                    break;
                }
            }
        }
        t.expect(!parsed && budget->exceeded() && attribute.tag == "OLD"
                     && budget->used() == 3u,
                 "one-byte-under ATTRIB tag replacement preserves its old value and charge");
        attribute.resetAttribDwgState();
        t.expect(budget->used() == 0u,
                 "rejected ATTRIB tag replacement releases its remaining lease on reset");
    }
    {
        auto budget = std::make_shared<DxfReadRetainedBudget>(24u);
        AttdefParseProbe definition;
        bool parsed = true;
        {
            std::istringstream input(source);
            std::unique_ptr<dxfReader> reader =
                std::make_unique<dxfReaderAscii>(&input);
            reader->setRetainedByteBudget(budget);
            int code = 0;
            while (reader->readRec(&code)) {
                if (!definition.parseCode(code, reader)) {
                    parsed = false;
                    break;
                }
            }
        }
        t.expect(parsed && definition.tag == "TAG" && budget->used() == 3u,
                 "ATTDEF code-2 delegation uses the inherited ATTRIB tag owner");
        definition.resetAttribDwgState();
        t.expect(budget->used() == 0u,
                 "ATTDEF reset path releases the inherited tag lease");
    }
}

void testDxfAttdefPromptOwnerBudget(TestContext& t) {
    class AttdefParseProbe final : public DRW_Attdef {
    public:
        using DRW_Attdef::parseCode;
        using DRW_Attdef::resetDwgState;
    };

    const std::string source = "3\nOLD\n3\nPROMPT\n";
    {
        auto budget = std::make_shared<DxfReadRetainedBudget>(45u);
        AttdefParseProbe definition;
        bool parsed = true;
        {
            std::istringstream input(source);
            std::unique_ptr<dxfReader> reader =
                std::make_unique<dxfReaderAscii>(&input);
            reader->setRetainedByteBudget(budget);
            int code = 0;
            while (reader->readRec(&code)) {
                if (!definition.parseCode(code, reader)) {
                    parsed = false;
                    break;
                }
            }
        }
        t.expect(parsed && definition.prompt == "PROMPT"
                     && budget->used() == 6u,
                 "ATTDEF prompt replacement retains only the live value at the exact transient peak");
        AttdefParseProbe copy(definition);
        AttdefParseProbe assigned;
        assigned = definition;
        definition.resetDwgState();
        t.expect(budget->used() == 6u && copy.prompt == "PROMPT"
                     && assigned.prompt == "PROMPT",
                 "ATTDEF prompt lease survives copy construction and assignment");
        copy.resetDwgState();
        t.expect(budget->used() == 6u,
                 "ATTDEF assignment copy keeps the prompt charge after sibling reset");
        assigned.resetDwgState();
        t.expect(budget->used() == 0u,
                 "final ATTDEF reset releases its prompt lease");
    }
    {
        auto budget = std::make_shared<DxfReadRetainedBudget>(44u);
        AttdefParseProbe definition;
        bool parsed = true;
        {
            std::istringstream input(source);
            std::unique_ptr<dxfReader> reader =
                std::make_unique<dxfReaderAscii>(&input);
            reader->setRetainedByteBudget(budget);
            int code = 0;
            while (reader->readRec(&code)) {
                if (!definition.parseCode(code, reader)) {
                    parsed = false;
                    break;
                }
            }
        }
        t.expect(!parsed && budget->exceeded() && definition.prompt == "OLD"
                     && budget->used() == 3u,
                 "one-byte-under ATTDEF prompt replacement preserves its prior value and charge");
        definition.resetDwgState();
        t.expect(budget->used() == 0u,
                 "rejected ATTDEF prompt replacement releases its lease on reset");
    }
    {
        const std::string nestedSource =
            "100\nEmbedded Object\n3\nCONT\n"
            "100\nAcDbAttributeDefinition\n3\nPROMPT\n";
        auto budget = std::make_shared<DxfReadRetainedBudget>(1024u);
        AttdefParseProbe definition;
        bool parsed = true;
        {
            std::istringstream input(nestedSource);
            std::unique_ptr<dxfReader> reader =
                std::make_unique<dxfReaderAscii>(&input);
            reader->setRetainedByteBudget(budget);
            int code = 0;
            while (reader->readRec(&code)) {
                if (!definition.parseCode(code, reader)) {
                    parsed = false;
                    break;
                }
            }
        }
        t.expect(parsed && definition.mtext != nullptr
                     && definition.mtext->text == "CONT"
                     && definition.prompt == "PROMPT" && budget->used() == 10u,
                 "embedded MTEXT code-3 continuation and later ATTDEF prompt keep separate owners");
        definition.resetDwgState();
        t.expect(budget->used() == 0u,
                 "ATTDEF reset releases both prompt and embedded-MTEXT text leases");
    }
}

void testDxfDimensionStyleOwnerBudget(TestContext& t) {
    class DimensionParseProbe final : public DRW_Dimension {
    public:
        using DRW_Dimension::parseCode;
        using DRW_Dimension::resetDwgState;
    };

    const std::string source = "3\nOLD\n3\nDIMSTYLE\n";
    {
        auto budget = std::make_shared<DxfReadRetainedBudget>(59u);
        DimensionParseProbe dimension;
        bool parsed = true;
        {
            std::istringstream input(source);
            std::unique_ptr<dxfReader> reader =
                std::make_unique<dxfReaderAscii>(&input);
            reader->setRetainedByteBudget(budget);
            int code = 0;
            while (reader->readRec(&code)) {
                if (!dimension.parseCode(code, reader)) {
                    parsed = false;
                    break;
                }
            }
        }
        t.expect(parsed && dimension.getStyle() == "DIMSTYLE"
                     && budget->used() == 8u,
                 "DIMENSION style replacement retains only its live value at the exact transient peak");
        DimensionParseProbe copy(dimension);
        DimensionParseProbe assigned;
        assigned = dimension;
        dimension.resetDwgState();
        t.expect(budget->used() == 8u && copy.getStyle() == "DIMSTYLE"
                     && assigned.getStyle() == "DIMSTYLE",
                 "DIMENSION style lease survives copy construction and assignment");
        copy.resetDwgState();
        t.expect(budget->used() == 8u,
                 "DIMENSION assignment copy keeps the style charge after sibling reset");
        assigned.resetDwgState();
        t.expect(budget->used() == 0u,
                 "final DIMENSION reset releases its style lease");
    }
    {
        auto budget = std::make_shared<DxfReadRetainedBudget>(58u);
        DimensionParseProbe dimension;
        bool parsed = true;
        {
            std::istringstream input(source);
            std::unique_ptr<dxfReader> reader =
                std::make_unique<dxfReaderAscii>(&input);
            reader->setRetainedByteBudget(budget);
            int code = 0;
            while (reader->readRec(&code)) {
                if (!dimension.parseCode(code, reader)) {
                    parsed = false;
                    break;
                }
            }
        }
        t.expect(!parsed && budget->exceeded()
                     && dimension.getStyle() == "OLD" && budget->used() == 3u,
                 "one-byte-under DIMENSION style replacement preserves the previous style and charge");
        dimension.resetDwgState();
        t.expect(budget->used() == 0u,
                 "rejected DIMENSION style replacement releases its lease on reset");
    }
}

void testDxfDimensionTextOwnerBudget(TestContext& t) {
    class DimensionParseProbe final : public DRW_Dimension {
    public:
        using DRW_Dimension::parseCode;
        using DRW_Dimension::resetDwgState;
    };

    const std::string source = "1\nOLD\n1\nDIMTEXT\n";
    {
        auto budget = std::make_shared<DxfReadRetainedBudget>(52u);
        DimensionParseProbe dimension;
        bool parsed = true;
        {
            std::istringstream input(source);
            std::unique_ptr<dxfReader> reader =
                std::make_unique<dxfReaderAscii>(&input);
            reader->setRetainedByteBudget(budget);
            int code = 0;
            while (reader->readRec(&code)) {
                if (!dimension.parseCode(code, reader)) {
                    parsed = false;
                    break;
                }
            }
        }
        t.expect(parsed && dimension.getText() == "DIMTEXT"
                     && budget->used() == 7u,
                 "DIMENSION custom text replacement retains only its live value at the exact transient peak");
        DimensionParseProbe copy(dimension);
        DimensionParseProbe assigned;
        assigned = dimension;
        dimension.resetDwgState();
        t.expect(budget->used() == 7u && copy.getText() == "DIMTEXT"
                     && assigned.getText() == "DIMTEXT",
                 "DIMENSION custom text lease survives copy construction and assignment");
        copy.resetDwgState();
        t.expect(budget->used() == 7u,
                 "DIMENSION assignment copy keeps the text charge after sibling reset");
        assigned.resetDwgState();
        t.expect(budget->used() == 0u,
                 "final DIMENSION reset releases its custom text lease");
    }
    {
        auto budget = std::make_shared<DxfReadRetainedBudget>(51u);
        DimensionParseProbe dimension;
        bool parsed = true;
        {
            std::istringstream input(source);
            std::unique_ptr<dxfReader> reader =
                std::make_unique<dxfReaderAscii>(&input);
            reader->setRetainedByteBudget(budget);
            int code = 0;
            while (reader->readRec(&code)) {
                if (!dimension.parseCode(code, reader)) {
                    parsed = false;
                    break;
                }
            }
        }
        t.expect(!parsed,
                 "under-cap DIMENSION text replacement is rejected");
        t.expect(budget->exceeded(),
                 "under-cap DIMENSION text replacement latches the budget failure");
        t.expect(dimension.getText() == "OLD",
                 "under-cap DIMENSION text replacement preserves the previous value");
        t.expect(budget->used() == 3u,
                 "under-cap DIMENSION text replacement preserves only the previous field charge");
        dimension.resetDwgState();
        t.expect(budget->used() == 0u,
                 "rejected DIMENSION text replacement releases its lease on reset");
    }
}

void testDxfDimensionBlockNameOwnerBudget(TestContext& t) {
    class DimensionParseProbe final : public DRW_Dimension {
    public:
        using DRW_Dimension::parseCode;
        using DRW_Dimension::resetDwgState;
    };

    const std::string source = "2\nOLD\n2\n*D1234\n";
    const auto acceptsAtLimit = [&source](std::size_t limit) {
        auto budget = std::make_shared<DxfReadRetainedBudget>(limit);
        DimensionParseProbe dimension;
        std::istringstream input(source);
        std::unique_ptr<dxfReader> reader =
            std::make_unique<dxfReaderAscii>(&input);
        reader->setRetainedByteBudget(budget);
        bool parsed = true;
        int code = 0;
        while (reader->readRec(&code)) {
            if (!dimension.parseCode(code, reader)) {
                parsed = false;
                break;
            }
        }
        return parsed && dimension.getName() == "*D1234"
            && budget->used() == 6u && !budget->exceeded();
    };

    std::size_t low = 0u;
    std::size_t high = 4096u;
    t.expect(acceptsAtLimit(high),
             "DIMENSION block-name control succeeds with ample retained-byte budget");
    while (low < high) {
        const std::size_t middle = low + (high - low) / 2u;
        if (acceptsAtLimit(middle))
            high = middle;
        else
            low = middle + 1u;
    }
    const std::size_t exactPeak = low;
    t.expect(exactPeak > 0u && acceptsAtLimit(exactPeak),
             "DIMENSION block-name control establishes its minimum admitted budget");

    {
        auto budget = std::make_shared<DxfReadRetainedBudget>(exactPeak);
        DimensionParseProbe dimension;
        bool parsed = true;
        {
            std::istringstream input(source);
            std::unique_ptr<dxfReader> reader =
                std::make_unique<dxfReaderAscii>(&input);
            reader->setRetainedByteBudget(budget);
            int code = 0;
            while (reader->readRec(&code)) {
                if (!dimension.parseCode(code, reader)) {
                    parsed = false;
                    break;
                }
            }
        }
        t.expect(parsed && dimension.getName() == "*D1234"
                     && budget->used() == 6u,
                 "DIMENSION block-name replacement succeeds at the measured exact peak");
        DimensionParseProbe copy(dimension);
        DimensionParseProbe assigned;
        assigned = dimension;
        dimension.resetDwgState();
        t.expect(budget->used() == 6u && copy.getName() == "*D1234"
                     && assigned.getName() == "*D1234",
                 "DIMENSION block-name lease survives copy construction and assignment");
        copy.resetDwgState();
        t.expect(budget->used() == 6u,
                 "DIMENSION assignment copy retains the block-name charge after sibling reset");
        assigned.resetDwgState();
        t.expect(budget->used() == 0u,
                 "final DIMENSION reset releases its block-name lease");
    }

    {
        auto budget = std::make_shared<DxfReadRetainedBudget>(exactPeak - 1u);
        DimensionParseProbe dimension;
        bool parsed = true;
        {
            std::istringstream input(source);
            std::unique_ptr<dxfReader> reader =
                std::make_unique<dxfReaderAscii>(&input);
            reader->setRetainedByteBudget(budget);
            int code = 0;
            while (reader->readRec(&code)) {
                if (!dimension.parseCode(code, reader)) {
                    parsed = false;
                    break;
                }
            }
        }
        t.expect(!parsed && budget->exceeded()
                     && dimension.getName() == "OLD"
                     && budget->used() == 3u,
                 "one-byte-under DIMENSION block-name replacement preserves the old value and charge");
        dimension.resetDwgState();
        t.expect(budget->used() == 0u,
                 "rejected DIMENSION block-name replacement releases its lease on reset");
    }

    std::ostringstream binaryOutput(std::ios::out | std::ios::binary);
    dxfWriterBinary binaryWriter(&binaryOutput);
    const bool binaryWritten = binaryWriter.writeString(2, "OLD")
        && binaryWriter.writeString(2, "*D1234");
    t.expect(binaryWritten && !binaryWriter.hasWriteError(),
             "generated Binary DIMENSION block-name records are writable");
    if (!binaryWritten || binaryWriter.hasWriteError())
        return;
    const std::string binarySource = binaryOutput.str();
    const auto parseBinary = [&binarySource](
            std::size_t limit, DimensionParseProbe* destination,
            std::shared_ptr<DxfReadRetainedBudget>* outputBudget,
            bool* transferred) {
        auto budget = std::make_shared<DxfReadRetainedBudget>(limit);
        DimensionParseProbe dimension;
        std::istringstream input(binarySource,
                                 std::ios::in | std::ios::binary);
        std::unique_ptr<dxfReader> reader =
            std::make_unique<dxfReaderBinary>(&input);
        reader->setRetainedByteBudget(budget);
        bool parsed = true;
        int code = 0;
        while (reader->readRec(&code)) {
            if (!dimension.parseCode(code, reader)) {
                parsed = false;
                break;
            }
            if (code == 2 && transferred != nullptr)
                *transferred = reader->getStringView().empty();
        }
        if (destination != nullptr)
            *destination = dimension;
        if (outputBudget != nullptr)
            *outputBudget = budget;
        return parsed && !budget->exceeded();
    };
    std::size_t binaryLow = 0u;
    std::size_t binaryHigh = binarySource.size() * 16u + 4096u;
    while (binaryLow < binaryHigh) {
        const std::size_t middle = binaryLow + (binaryHigh - binaryLow) / 2u;
        if (parseBinary(middle, nullptr, nullptr, nullptr))
            binaryHigh = middle;
        else
            binaryLow = middle + 1u;
    }
    DimensionParseProbe binaryAdmitted;
    std::shared_ptr<DxfReadRetainedBudget> binaryBudget;
    bool binaryTokenTransferred = false;
    const bool binaryExact = parseBinary(binaryLow, &binaryAdmitted,
                                         &binaryBudget,
                                         &binaryTokenTransferred);
    t.expect(binaryExact && binaryTokenTransferred
                 && binaryAdmitted.getName() == "*D1234"
                 && binaryBudget != nullptr && binaryBudget->used() == 6u,
             "Binary DIMENSION group-2 token transfers into the final block-name owner");
    if (binaryLow != 0u) {
        DimensionParseProbe binaryRejected;
        std::shared_ptr<DxfReadRetainedBudget> binaryUnderBudget;
        const bool binaryUnder = parseBinary(binaryLow - 1u,
                                             &binaryRejected,
                                             &binaryUnderBudget, nullptr);
        t.expect(!binaryUnder && binaryRejected.getName() == "OLD"
                     && binaryUnderBudget != nullptr
                     && binaryUnderBudget->exceeded()
                     && binaryUnderBudget->used() == 3u,
                 "one-byte-under Binary DIMENSION replacement preserves the prior block name and charge");
    }
}

void testDxfToleranceTextOwnerBudget(TestContext& t) {
    class ToleranceParseProbe final : public DRW_Tolerance {
    public:
        using DRW_Tolerance::parseCode;
        using DRW_Tolerance::resetDwgState;
    };

    const std::string source = "1\nOLD\n1\nDIMTEXT\n";
    {
        auto budget = std::make_shared<DxfReadRetainedBudget>(52u);
        ToleranceParseProbe tolerance;
        bool parsed = true;
        {
            std::istringstream input(source);
            std::unique_ptr<dxfReader> reader =
                std::make_unique<dxfReaderAscii>(&input);
            reader->setRetainedByteBudget(budget);
            int code = 0;
            while (reader->readRec(&code)) {
                if (!tolerance.parseCode(code, reader)) {
                    parsed = false;
                    break;
                }
            }
        }
        t.expect(parsed && tolerance.text == "DIMTEXT"
                     && budget->used() == 7u,
                 "TOLERANCE visual-text replacement retains only its live value at the exact transient peak");
        ToleranceParseProbe copy(tolerance);
        ToleranceParseProbe assigned;
        assigned = tolerance;
        tolerance.resetDwgState();
        t.expect(budget->used() == 7u && copy.text == "DIMTEXT"
                     && assigned.text == "DIMTEXT",
                 "TOLERANCE text lease survives copy construction and assignment");
        copy.resetDwgState();
        t.expect(budget->used() == 7u,
                 "TOLERANCE assignment copy keeps the text charge after sibling reset");
        assigned.resetDwgState();
        t.expect(budget->used() == 0u,
                 "final TOLERANCE reset releases its visual-text lease");
    }
    {
        auto budget = std::make_shared<DxfReadRetainedBudget>(51u);
        ToleranceParseProbe tolerance;
        bool parsed = true;
        {
            std::istringstream input(source);
            std::unique_ptr<dxfReader> reader =
                std::make_unique<dxfReaderAscii>(&input);
            reader->setRetainedByteBudget(budget);
            int code = 0;
            while (reader->readRec(&code)) {
                if (!tolerance.parseCode(code, reader)) {
                    parsed = false;
                    break;
                }
            }
        }
        t.expect(!parsed && budget->exceeded()
                     && tolerance.text == "OLD" && budget->used() == 3u,
                 "one-byte-under TOLERANCE text replacement preserves the previous value and charge");
        tolerance.resetDwgState();
        t.expect(budget->used() == 0u,
                 "rejected TOLERANCE text replacement releases its lease on reset");
    }
}

void testDxfToleranceStyleNameOwnerBudget(TestContext& t) {
    class ToleranceParseProbe final : public DRW_Tolerance {
    public:
        using DRW_Tolerance::parseCode;
        using DRW_Tolerance::resetDwgState;
    };

    const std::string source = "3\nOLD\n3\nDIMSTYLE\n";
    {
        auto budget = std::make_shared<DxfReadRetainedBudget>(59u);
        ToleranceParseProbe tolerance;
        bool parsed = true;
        {
            std::istringstream input(source);
            std::unique_ptr<dxfReader> reader =
                std::make_unique<dxfReaderAscii>(&input);
            reader->setRetainedByteBudget(budget);
            int code = 0;
            while (reader->readRec(&code)) {
                if (!tolerance.parseCode(code, reader)) {
                    parsed = false;
                    break;
                }
            }
        }
        t.expect(parsed && tolerance.dimStyleName == "DIMSTYLE"
                     && budget->used() == 8u,
                 "TOLERANCE style-name replacement retains only its live value at the exact transient peak");
        ToleranceParseProbe copy(tolerance);
        ToleranceParseProbe assigned;
        assigned = tolerance;
        tolerance.resetDwgState();
        t.expect(budget->used() == 8u && copy.dimStyleName == "DIMSTYLE"
                     && assigned.dimStyleName == "DIMSTYLE",
                 "TOLERANCE style-name lease survives copy construction and assignment");
        copy.resetDwgState();
        t.expect(budget->used() == 8u,
                 "TOLERANCE assignment copy keeps the style-name charge after sibling reset");
        assigned.resetDwgState();
        t.expect(budget->used() == 0u,
                 "final TOLERANCE reset releases its style-name lease");
    }
    {
        auto budget = std::make_shared<DxfReadRetainedBudget>(58u);
        ToleranceParseProbe tolerance;
        bool parsed = true;
        {
            std::istringstream input(source);
            std::unique_ptr<dxfReader> reader =
                std::make_unique<dxfReaderAscii>(&input);
            reader->setRetainedByteBudget(budget);
            int code = 0;
            while (reader->readRec(&code)) {
                if (!tolerance.parseCode(code, reader)) {
                    parsed = false;
                    break;
                }
            }
        }
        t.expect(!parsed && budget->exceeded()
                     && tolerance.dimStyleName == "OLD"
                     && budget->used() == 3u,
                 "one-byte-under TOLERANCE style-name replacement preserves the prior value and charge");
        tolerance.resetDwgState();
        t.expect(budget->used() == 0u,
                 "rejected TOLERANCE style-name replacement releases its lease on reset");
    }
}

void testDxfBlockXrefPathOwnerBudget(TestContext& t) {
    class BlockParseProbe final : public DRW_Block {
    public:
        using DRW_Block::parseCode;
        using DRW_Block::resetDwgState;
    };

    const std::string source = "1\nOLD\n1\nDIMTEXT\n";
    {
        auto budget = std::make_shared<DxfReadRetainedBudget>(52u);
        BlockParseProbe block;
        bool parsed = true;
        {
            std::istringstream input(source);
            std::unique_ptr<dxfReader> reader =
                std::make_unique<dxfReaderAscii>(&input);
            reader->setRetainedByteBudget(budget);
            int code = 0;
            while (reader->readRec(&code)) {
                if (!block.parseCode(code, reader)) {
                    parsed = false;
                    break;
                }
            }
        }
        t.expect(parsed && block.xrefPath == "DIMTEXT"
                     && budget->used() == 7u,
                 "BLOCK xref-path replacement retains only its live value at the exact transient peak");
        BlockParseProbe copy(block);
        BlockParseProbe assigned;
        assigned = block;
        block.resetDwgState();
        t.expect(budget->used() == 7u && copy.xrefPath == "DIMTEXT"
                     && assigned.xrefPath == "DIMTEXT",
                 "BLOCK xref-path lease survives copy construction and assignment");
        copy.resetDwgState();
        t.expect(budget->used() == 7u,
                 "BLOCK assignment copy keeps the xref-path charge after sibling reset");
        assigned.resetDwgState();
        t.expect(budget->used() == 0u,
                 "final BLOCK reset releases its xref-path lease");
    }
    {
        auto budget = std::make_shared<DxfReadRetainedBudget>(51u);
        BlockParseProbe block;
        bool parsed = true;
        {
            std::istringstream input(source);
            std::unique_ptr<dxfReader> reader =
                std::make_unique<dxfReaderAscii>(&input);
            reader->setRetainedByteBudget(budget);
            int code = 0;
            while (reader->readRec(&code)) {
                if (!block.parseCode(code, reader)) {
                    parsed = false;
                    break;
                }
            }
        }
        t.expect(!parsed && budget->exceeded()
                     && block.xrefPath == "OLD" && budget->used() == 3u,
                 "one-byte-under BLOCK xref-path replacement preserves the prior value and charge");
        block.resetDwgState();
        t.expect(budget->used() == 0u,
                 "rejected BLOCK xref-path replacement releases its lease on reset");
    }
}

void testDxfBlockNameOwnerBudget(TestContext& t) {
    class BlockParseProbe final : public DRW_Block {
    public:
        using DRW_Block::parseCode;
        using DRW_Block::resetDwgState;
    };

    const std::string source = "2\nOLD\n2\nDIMNAME\n";
    {
        auto budget = std::make_shared<DxfReadRetainedBudget>(52u);
        BlockParseProbe block;
        bool parsed = true;
        {
            std::istringstream input(source);
            std::unique_ptr<dxfReader> reader =
                std::make_unique<dxfReaderAscii>(&input);
            reader->setRetainedByteBudget(budget);
            int code = 0;
            while (reader->readRec(&code)) {
                if (!block.parseCode(code, reader)) {
                    parsed = false;
                    break;
                }
            }
        }
        t.expect(parsed && block.name == "DIMNAME"
                     && budget->used() == 7u,
                 "BLOCK name replacement retains only its live value at the exact transient peak");
        BlockParseProbe copy(block);
        BlockParseProbe assigned;
        assigned = block;
        block.resetDwgState();
        t.expect(budget->used() == 7u && copy.name == "DIMNAME"
                     && assigned.name == "DIMNAME",
                 "BLOCK name lease survives copy construction and assignment");
        copy.resetDwgState();
        t.expect(budget->used() == 7u,
                 "BLOCK assignment copy keeps the name charge after sibling reset");
        assigned.resetDwgState();
        t.expect(budget->used() == 0u,
                 "final BLOCK reset releases its name lease");
    }
    {
        auto budget = std::make_shared<DxfReadRetainedBudget>(51u);
        BlockParseProbe block;
        bool parsed = true;
        {
            std::istringstream input(source);
            std::unique_ptr<dxfReader> reader =
                std::make_unique<dxfReaderAscii>(&input);
            reader->setRetainedByteBudget(budget);
            int code = 0;
            while (reader->readRec(&code)) {
                if (!block.parseCode(code, reader)) {
                    parsed = false;
                    break;
                }
            }
        }
        t.expect(!parsed && budget->exceeded() && block.name == "OLD"
                     && budget->used() == 3u,
                 "one-byte-under BLOCK name replacement preserves the prior value and charge");
        block.resetDwgState();
        t.expect(budget->used() == 0u,
                 "rejected BLOCK name replacement releases its lease on reset");
    }
}

void testDxfMLineStyleNameOwnerBudget(TestContext& t) {
    class MLineParseProbe final : public DRW_MLine {
    public:
        using DRW_MLine::parseCode;
        using DRW_MLine::resetDwgState;
    };

    for (const bool binary : {false, true}) {
        std::ostringstream wire(std::ios::out | std::ios::binary);
        std::unique_ptr<dxfWriter> writer = binary
            ? std::unique_ptr<dxfWriter>(new dxfWriterBinary(&wire))
            : std::unique_ptr<dxfWriter>(new dxfWriterAscii(&wire));
        const bool writable = writer->writeString(2, "OLD")
            && writer->writeString(2, "DIMNAME");
        t.expect(writable,
                 "generated MLINE style-name owner records are writable");
        if (!writable)
            continue;
        const std::string source = wire.str();

        auto budget = std::make_shared<DxfReadRetainedBudget>(52u);
        MLineParseProbe line;
        bool parsed = true;
        bool tokensTransferred = true;
        {
            std::istringstream input(source,
                                     std::ios::in | std::ios::binary);
            std::unique_ptr<dxfReader> reader = binary
                ? std::unique_ptr<dxfReader>(new dxfReaderBinary(&input))
                : std::unique_ptr<dxfReader>(new dxfReaderAscii(&input));
            reader->setRetainedByteBudget(budget);
            int code = 0;
            while (reader->readRec(&code)) {
                if (!line.parseCode(code, reader)) {
                    parsed = false;
                    break;
                }
                if (code == 2 && !reader->getStringView().empty())
                    tokensTransferred = false;
            }
        }
        t.expect(parsed && line.styleName == "DIMNAME"
                     && budget->used() == 7u,
                 "MLINE style-name replacement retains only its live value at the exact transient peak");
        t.expect(tokensTransferred,
                 "MLINE transfers style-name tokens from the ASCII/Binary reader");
        MLineParseProbe copy(line);
        MLineParseProbe assigned;
        assigned = line;
        line.resetDwgState();
        t.expect(budget->used() == 7u && copy.styleName == "DIMNAME"
                     && assigned.styleName == "DIMNAME",
                 "MLINE style-name lease survives copy construction and assignment");
        copy.resetDwgState();
        t.expect(budget->used() == 7u,
                 "MLINE assignment copy keeps the style-name charge after sibling reset");
        assigned.resetDwgState();
        t.expect(budget->used() == 0u,
                 "final MLINE reset releases its style-name lease");
        auto underBudget = std::make_shared<DxfReadRetainedBudget>(51u);
        MLineParseProbe underLine;
        bool underParsed = true;
        {
            std::istringstream input(source,
                                     std::ios::in | std::ios::binary);
            std::unique_ptr<dxfReader> reader = binary
                ? std::unique_ptr<dxfReader>(new dxfReaderBinary(&input))
                : std::unique_ptr<dxfReader>(new dxfReaderAscii(&input));
            reader->setRetainedByteBudget(underBudget);
            int code = 0;
            while (reader->readRec(&code)) {
                if (!underLine.parseCode(code, reader)) {
                    underParsed = false;
                    break;
                }
            }
        }
        t.expect(!underParsed && underBudget->exceeded()
                     && underLine.styleName == "OLD"
                     && underBudget->used() == 3u,
                 "one-byte-under MLINE style-name replacement preserves the prior value and charge");
        underLine.resetDwgState();
        t.expect(underBudget->used() == 0u,
                 "rejected MLINE style-name replacement releases its lease on reset");
    }
}

void testDxfOle2FrameClientOwnerBudget(TestContext& t) {
    class Ole2FrameParseProbe final : public DRW_Ole2Frame {
    public:
        using DRW_Ole2Frame::parseCode;
        using DRW_Ole2Frame::resetDwgState;
    };

    const std::string source = "3\nOLD\n3\nDIMTEXT\n";
    {
        auto budget = std::make_shared<DxfReadRetainedBudget>(52u);
        Ole2FrameParseProbe frame;
        bool parsed = true;
        {
            std::istringstream input(source);
            std::unique_ptr<dxfReader> reader =
                std::make_unique<dxfReaderAscii>(&input);
            reader->setRetainedByteBudget(budget);
            int code = 0;
            while (reader->readRec(&code)) {
                if (!frame.parseCode(code, reader)) {
                    parsed = false;
                    break;
                }
            }
        }
        t.expect(parsed && frame.m_oleClient == "DIMTEXT"
                     && budget->used() == 7u,
                 "OLE2FRAME client replacement retains only its live value at the exact transient peak");
        Ole2FrameParseProbe copy(frame);
        Ole2FrameParseProbe assigned;
        assigned = frame;
        frame.resetDwgState();
        t.expect(budget->used() == 7u && copy.m_oleClient == "DIMTEXT"
                     && assigned.m_oleClient == "DIMTEXT",
                 "OLE2FRAME client lease survives copy construction and assignment");
        copy.resetDwgState();
        t.expect(budget->used() == 7u,
                 "OLE2FRAME assignment copy keeps the client charge after sibling reset");
        assigned.resetDwgState();
        t.expect(budget->used() == 0u,
                 "final OLE2FRAME reset releases its client lease");
    }
    {
        auto budget = std::make_shared<DxfReadRetainedBudget>(51u);
        Ole2FrameParseProbe frame;
        bool parsed = true;
        {
            std::istringstream input(source);
            std::unique_ptr<dxfReader> reader =
                std::make_unique<dxfReaderAscii>(&input);
            reader->setRetainedByteBudget(budget);
            int code = 0;
            while (reader->readRec(&code)) {
                if (!frame.parseCode(code, reader)) {
                    parsed = false;
                    break;
                }
            }
        }
        t.expect(!parsed && budget->exceeded()
                     && frame.m_oleClient == "OLD" && budget->used() == 3u,
                 "one-byte-under OLE2FRAME client replacement preserves the prior value and charge");
        frame.resetDwgState();
        t.expect(budget->used() == 0u,
                 "rejected OLE2FRAME client replacement releases its lease on reset");
    }
}

void testDxfLeaderStyleOwnerBudget(TestContext& t) {
    class LeaderParseProbe final : public DRW_Leader {
    public:
        using DRW_Leader::parseCode;
        using DRW_Leader::resetDwgState;
    };

    const std::string source = "3\nOLD\n3\nLEADER\n";
    {
        auto budget = std::make_shared<DxfReadRetainedBudget>(45u);
        LeaderParseProbe leader;
        bool parsed = true;
        {
            std::istringstream input(source);
            std::unique_ptr<dxfReader> reader =
                std::make_unique<dxfReaderAscii>(&input);
            reader->setRetainedByteBudget(budget);
            int code = 0;
            while (reader->readRec(&code)) {
                if (!leader.parseCode(code, reader)) {
                    parsed = false;
                    break;
                }
            }
        }
        t.expect(parsed && leader.style == "LEADER" && budget->used() == 6u,
                 "LEADER style replacement retains only the live field at the exact transient peak");
        LeaderParseProbe copy(leader);
        LeaderParseProbe assigned;
        assigned = leader;
        leader.resetDwgState();
        t.expect(budget->used() == 6u && copy.style == "LEADER"
                     && assigned.style == "LEADER",
                 "LEADER style lease survives copy construction and assignment");
        copy.resetDwgState();
        t.expect(budget->used() == 6u,
                 "LEADER assignment copy keeps the style charge after sibling reset");
        assigned.resetDwgState();
        t.expect(budget->used() == 0u,
                 "final LEADER reset releases its style lease");
    }
    {
        auto budget = std::make_shared<DxfReadRetainedBudget>(44u);
        LeaderParseProbe leader;
        bool parsed = true;
        {
            std::istringstream input(source);
            std::unique_ptr<dxfReader> reader =
                std::make_unique<dxfReaderAscii>(&input);
            reader->setRetainedByteBudget(budget);
            int code = 0;
            while (reader->readRec(&code)) {
                if (!leader.parseCode(code, reader)) {
                    parsed = false;
                    break;
                }
            }
        }
        t.expect(!parsed && budget->exceeded() && leader.style == "OLD"
                     && budget->used() == 3u,
                 "one-byte-under LEADER style replacement preserves its previous value and charge");
        leader.resetDwgState();
        t.expect(budget->used() == 0u,
                 "rejected LEADER style replacement releases its lease on reset");
    }
}

void testDxfXDataStringOwnerBudget(TestContext& t) {
    class LineParseProbe final : public DRW_Line {
    public:
        using DRW_Line::parseCode;
    };
    class LayerParseProbe final : public DRW_Layer {
    public:
        using DRW_Layer::parseCode;
    };

    const std::string source =
        "1000\nalpha\n1001\nAPP\n1002\n{\n1003\nLayer\n"
        "1004\nA1B2\n1005\nA1\n";
    std::ostringstream binaryBytes;
    dxfWriterBinary binaryWriter(&binaryBytes);
    const int binaryCodes[] = {1000, 1001, 1002, 1003, 1004, 1005};
    const char* binaryValues[] = {"alpha", "APP", "{", "Layer", "A1B2", "A1"};
    bool binaryWritten = true;
    for (std::size_t index = 0; index < 6u; ++index)
        binaryWritten = binaryWriter.writeString(binaryCodes[index],
                                                   binaryValues[index])
            && binaryWritten;
    const auto stringsMatch = [](const std::array<const DRW_Variant*, 6>& values) {
        const int codes[] = {1000, 1001, 1002, 1003, 1004, 1005};
        const char* strings[] = {"alpha", "APP", "{", "Layer", "A1B2", "A1"};
        for (std::size_t index = 0; index < values.size(); ++index) {
            if (values[index] == nullptr
                || values[index]->code() != codes[index]
                || values[index]->type() != DRW_Variant::STRING
                || values[index]->content.s == nullptr
                || *values[index]->content.s != strings[index])
                return false;
        }
        return true;
    };
    const auto parse = [&source](auto& model,
                                 const std::shared_ptr<DxfReadRetainedBudget>& budget) {
        std::istringstream input(source);
        std::unique_ptr<dxfReader> reader =
            std::make_unique<dxfReaderAscii>(&input);
        reader->setRetainedByteBudget(budget);
        int code = 0;
        while (reader->readRec(&code)) {
            if (!model.parseCode(code, reader))
                return false;
            if (code >= 1000 && code <= 1005
                && !reader->getStringView().empty())
                return false;
        }
        return true;
    };
    const auto parseBinary = [&binaryBytes, &binaryWritten](
            auto& model,
            const std::shared_ptr<DxfReadRetainedBudget>& budget) {
        if (!binaryWritten)
            return false;
        std::istringstream input(binaryBytes.str(), std::ios::binary);
        std::unique_ptr<dxfReader> reader =
            std::make_unique<dxfReaderBinary>(&input);
        reader->setRetainedByteBudget(budget);
        int code = 0;
        while (reader->readRec(&code)) {
            if (!model.parseCode(code, reader))
                return false;
            if (code >= 1000 && code <= 1005
                && !reader->getStringView().empty())
                return false;
        }
        return true;
    };

    {
        auto budget = std::make_shared<DxfReadRetainedBudget>(44u);
        LineParseProbe line;
        const bool parsed = parse(line, budget);
        std::array<const DRW_Variant*, 6> values{};
        if (line.extData.size() == values.size()) {
            for (std::size_t index = 0; index < values.size(); ++index)
                values[index] = line.extData[index].get();
        }
        t.expect(parsed && stringsMatch(values) && budget->used() == 20u,
                 "entity typed XDATA strings, controls and raw spellings fit the exact peak and survive reader teardown");
        LineParseProbe copy(line);
        line.reset();
        t.expect(budget->used() == 20u,
                 "copied entity XDATA retains the shared source-read lease");
        copy.reset();
        t.expect(budget->used() == 0u,
                 "entity reset releases typed XDATA string ownership");
    }
    {
        auto budget = std::make_shared<DxfReadRetainedBudget>(43u);
        LineParseProbe line;
        const bool parsed = parse(line, budget);
        t.expect(!parsed && line.extData.size() == 3u && budget->exceeded()
                     && budget->used() == 9u,
                 "entity XDATA growth rejects one byte under the exact peak without appending the refused value");
        line.reset();
        t.expect(budget->used() == 0u,
                 "entity XDATA quota refusal releases its remaining owner lease on reset");
    }
    {
        auto budget = std::make_shared<DxfReadRetainedBudget>(44u);
        LayerParseProbe layer;
        const bool parsed = parse(layer, budget);
        std::array<const DRW_Variant*, 6> values{};
        if (layer.extData.size() == values.size()) {
            for (std::size_t index = 0; index < values.size(); ++index)
                values[index] = layer.extData[index];
        }
        t.expect(parsed && stringsMatch(values) && budget->used() == 20u,
                 "table-entry typed XDATA uses the same exact peak and retained-string owner");
        LayerParseProbe copy(layer);
        layer.reset();
        t.expect(budget->used() == 20u,
                 "copied table-entry XDATA retains the shared source-read lease");
        copy.reset();
        t.expect(budget->used() == 0u,
                 "table-entry reset releases typed XDATA string ownership");
    }
    {
        auto budget = std::make_shared<DxfReadRetainedBudget>(43u);
        LayerParseProbe layer;
        const bool parsed = parse(layer, budget);
        t.expect(!parsed && layer.extData.size() == 3u && budget->exceeded()
                     && budget->used() == 9u,
                 "table-entry XDATA quota refusal rolls back only the incomplete string insertion");
        layer.reset();
        t.expect(budget->used() == 0u,
                 "table-entry XDATA quota refusal releases its lease on reset");
    }
    {
        auto budget = std::make_shared<DxfReadRetainedBudget>(44u);
        LineParseProbe line;
        const bool parsed = parseBinary(line, budget);
        std::array<const DRW_Variant*, 6> values{};
        if (line.extData.size() == values.size()) {
            for (std::size_t index = 0; index < values.size(); ++index)
                values[index] = line.extData[index].get();
        }
        t.expect(parsed && stringsMatch(values) && budget->used() == 20u,
                 "binary entity XDATA transfers all string and binary tokens into retained owners");
    }
    {
        auto budget = std::make_shared<DxfReadRetainedBudget>(44u);
        LayerParseProbe layer;
        const bool parsed = parseBinary(layer, budget);
        std::array<const DRW_Variant*, 6> values{};
        if (layer.extData.size() == values.size()) {
            for (std::size_t index = 0; index < values.size(); ++index)
                values[index] = layer.extData[index];
        }
        t.expect(parsed && stringsMatch(values) && budget->used() == 20u,
                 "binary table-entry XDATA transfers all string and binary tokens into retained owners");
    }
}

void testDxfRawCarrierRetentionBudget(TestContext& t) {
    const std::string sectionSource =
        "0\nSECTION\n2\nUNKNOWN\n1\npayload\n0\nENDSEC\n0\nEOF\n";
    {
        dxfRW codec(nullptr);
        codec.setDxfReadRetainedByteBudget(sectionSource.size() + 63u);
        RawCarrierRetentionSink sink;
        std::string content = sectionSource;
        t.expect(codec.readAscii(&sink, false, content)
                     && sink.sectionCount == 1u
                     && sink.section.m_name == "UNKNOWN"
                     && sink.section.m_groups.size() == 1u
                     && sink.section.m_groups.front().code() == 1
                     && sink.section.m_groups.front().type()
                            == DRW_Variant::STRING
                     && sink.section.m_groups.front().content.s != nullptr
                     && *sink.section.m_groups.front().content.s == "payload"
                     && sink.section.m_rawValues.size() == 1u
                     && sink.section.m_rawValues.front() == "payload"
                     && sink.section.m_retainedTextLease != nullptr
                     && sink.section.m_retainedTextLease->bytes() == 21u
                     && codec.m_activeDxfReadRetainedBudget->used() == 21u,
                 "unknown-section name plus typed/raw string copies share a lifetime lease at their exact generated peak");
        auto budget = codec.m_activeDxfReadRetainedBudget;
        sink.section = DRW_RawDxfSection{};
        t.expect(budget->used() == 0u,
                 "dropping the consumer's section value releases the shared carrier lease");
    }
    {
        dxfRW codec(nullptr);
        codec.setDxfReadRetainedByteBudget(sectionSource.size() + 62u);
        RawCarrierRetentionSink rejected;
        std::string content = sectionSource;
        const bool sectionRead = codec.readAscii(&rejected, false, content);
        t.expect(!sectionRead
                     && rejected.sectionCount == 0u
                     && codec.getLastDiagnostic().cause
                            == DRW::OperationCause::ResourceLimit
                     && codec.getLastDiagnostic().code
                            == "dxf-retained-byte-budget",
                 "raw section carrier insertion rejects before the over-budget group is copied or published");
    }

    const std::string longSectionName(32u * 1024u, 'U');
    std::string longSectionSource = "0\nSECTION\n2\n";
    longSectionSource.append(longSectionName);
    longSectionSource.append("\n1\npayload\n0\nENDSEC\n0\nEOF\n");
    {
        dxfRW codec(nullptr);
        RawCarrierRetentionSink sink;
        std::string content = longSectionSource;
        t.expect(codec.readAscii(&sink, false, content)
                     && sink.sectionCount == 1u
                     && sink.section.m_name == longSectionName
                     && sink.section.m_groups.size() == 1u
                     && sink.section.m_groups.front().code() == 1
                     && sink.section.m_groups.front().content.s != nullptr
                     && *sink.section.m_groups.front().content.s == "payload",
                 "long unknown-section name is copied only into its retained carrier owner before reader advancement");
    }

    const std::string objectSource =
        "0\nSECTION\n2\nOBJECTS\n0\nACMEOBJECT\n5\nA1\n1\npayload\n"
        "0\nENDSEC\n0\nEOF\n";
    {
        dxfRW codec(nullptr);
        codec.setDxfReadRetainedByteBudget(objectSource.size() + 70u);
        RawCarrierRetentionSink sink;
        std::string content = objectSource;
        t.expect(codec.readAscii(&sink, false, content)
                     && sink.objectCount == 1u
                     && sink.object.name == "ACMEOBJECT"
                     && sink.object.groups.size() == 2u
                     && sink.object.groups[0].content.s != nullptr
                     && *sink.object.groups[0].content.s == "A1"
                     && sink.object.groups[1].content.s != nullptr
                     && *sink.object.groups[1].content.s == "payload"
                     && sink.object.rawValues.size() == 2u
                     && sink.object.rawValues[0] == "A1"
                     && sink.object.rawValues[1] == "payload"
                     && sink.object.m_retainedTextLease != nullptr
                     && sink.object.m_retainedTextLease->bytes() == 28u
                     && codec.m_activeDxfReadRetainedBudget->used() == 28u,
                 "raw object name and source/typed value copies remain charged across record boundaries and publication");
    }
    {
        dxfRW codec(nullptr);
        codec.setDxfReadRetainedByteBudget(objectSource.size() + 69u);
        RawCarrierRetentionSink rejected;
        std::string content = objectSource;
        const bool objectRead = codec.readAscii(&rejected, false, content);
        t.expect(!objectRead
                     && rejected.objectCount == 0u
                     && codec.getLastDiagnostic().cause
                            == DRW::OperationCause::ResourceLimit
                     && codec.getLastDiagnostic().code
                            == "dxf-retained-byte-budget",
                 "raw object typed/raw destination growth rejects before callback publication");
    }
}

void testDxfUnknownTableNameView(TestContext& t) {
    const std::string tableName(96u, 'T');
    std::string content = "0\nSECTION\n2\nTABLES\n0\nTABLE\n2\n";
    content.append(tableName);
    content.append("\n0\nENDTAB\n0\nENDSEC\n0\nEOF\n");

    dxfRW codec(nullptr);
    FuzzInterface sink;
    const bool parsed = codec.readAscii(&sink, false, content);
    const auto diagnostic = codec.getLastDiagnostic();
    const auto skipped = std::find_if(
        diagnostic.secondary.begin(), diagnostic.secondary.end(),
        [](const DRW::OperationDiagnosticEntry& entry) {
            return entry.code == "unsupported-table-skipped";
        });
    const std::string expectedMessage =
        "skipped 1 unsupported nested TABLE(s); names: "
        + tableName.substr(0, 64u);
    t.expect(parsed && skipped != diagnostic.secondary.end()
                 && skipped->message == expectedMessage,
             "long unknown table names are matched as record-scoped views and only the bounded diagnostic prefix is retained");

    const auto parsesWithBudget = [&content](std::size_t limit) {
        dxfRW bounded(nullptr);
        bounded.setDxfReadRetainedByteBudget(limit);
        FuzzInterface boundedSink;
        std::string boundedContent = content;
        return bounded.readAscii(&boundedSink, false, boundedContent);
    };
    std::size_t low = 0u;
    std::size_t high = content.size() * 16u + 4096u;
    while (low < high) {
        const std::size_t middle = low + (high - low) / 2u;
        if (parsesWithBudget(middle))
            high = middle;
        else
            low = middle + 1u;
    }
    const std::size_t exactCap = low;
    t.expect(exactCap != 0u,
             "unknown-table diagnostic has a nonzero measured retained-byte peak");
    if (exactCap == 0u)
        return;

    dxfRW exact(nullptr);
    exact.setDxfReadRetainedByteBudget(exactCap);
    FuzzInterface exactSink;
    std::string exactContent = content;
    const bool exactRead = exact.readAscii(&exactSink, false, exactContent);
    const auto exactDiagnostic = exact.getLastDiagnostic();
    const auto exactSkipped = std::find_if(
        exactDiagnostic.secondary.begin(), exactDiagnostic.secondary.end(),
        [](const DRW::OperationDiagnosticEntry& entry) {
            return entry.code == "unsupported-table-skipped";
        });
    t.expect(exactCap != 0u && exactRead
                 && exactSkipped != exactDiagnostic.secondary.end()
                 && exactSkipped->message == expectedMessage
                 && exact.m_activeDxfReadRetainedBudget != nullptr
                 && exact.m_activeDxfReadRetainedBudget->used()
                        >= exactSkipped->message.size(),
             "unknown-table diagnostic remains charged to the exact retained-byte budget after reader completion");

    dxfRW underBudget(nullptr);
    underBudget.setDxfReadRetainedByteBudget(exactCap - 1u);
    FuzzInterface rejectedSink;
    std::string rejectedContent = content;
    const bool underRead = underBudget.readAscii(
        &rejectedSink, false, rejectedContent);
    const auto underDiagnostic = underBudget.getLastDiagnostic();
    t.expect(exactCap != 0u && !underRead
                 && underDiagnostic.cause == DRW::OperationCause::ResourceLimit
                 && underDiagnostic.code == "dxf-retained-byte-budget"
                 && underBudget.m_activeDxfReadRetainedBudget != nullptr
                 && underBudget.m_activeDxfReadRetainedBudget->exceeded(),
             "one-byte-under retained budget refuses unknown-table diagnostic publication with a resource-limit outcome");

    underBudget.setDxfReadRetainedByteBudget(exactCap);
    FuzzInterface retrySink;
    std::string retryContent = content;
    const bool retried = underBudget.readAscii(
        &retrySink, false, retryContent);
    const auto retryDiagnostic = underBudget.getLastDiagnostic();
    const auto retrySkipped = std::find_if(
        retryDiagnostic.secondary.begin(), retryDiagnostic.secondary.end(),
        [](const DRW::OperationDiagnosticEntry& entry) {
            return entry.code == "unsupported-table-skipped";
        });
    t.expect(retried && retrySkipped != retryDiagnostic.secondary.end()
                 && retrySkipped->message == expectedMessage,
             "same-facade exact-budget retry publishes the unknown-table diagnostic after refusal");
}

void testEmptyRawCarrierNameRetention(TestContext& t) {
    const auto verify = [&t](const std::string& content, bool entity,
                             std::size_t nameBytes) {
        // At the empty record's code-0 token, the reader retains strData and
        // rawData (2x) plus the 4x text-getter bound. The carrier name is a
        // separate retained destination, so this is the exact admission peak.
        const std::size_t exactPeak = content.size() + 7u * nameBytes;
        dxfRW exact(nullptr);
        exact.setDxfReadRetainedByteBudget(exactPeak);
        RawCarrierRetentionSink admitted;
        std::string input = content;
        const bool exactRead = exact.readAscii(&admitted, false, input);
        const DRW_RawDxfObject& carrier = entity ? admitted.entity : admitted.object;
        t.expect(exactRead
                     && (entity ? admitted.entityCount : admitted.objectCount) == 1u
                     && carrier.groups.empty()
                     && carrier.m_retainedTextLease != nullptr
                     && carrier.m_retainedTextLease->bytes() == nameBytes
                     && exact.m_activeDxfReadRetainedBudget->used() == nameBytes,
                 entity ? "empty raw-entity name lease fits the exact generated peak"
                        : "empty raw-object name lease fits the exact generated peak");

        dxfRW under(nullptr);
        under.setDxfReadRetainedByteBudget(exactPeak - 1u);
        RawCarrierRetentionSink rejected;
        input = content;
        t.expect(!under.readAscii(&rejected, false, input)
                     && (entity ? rejected.entityCount : rejected.objectCount) == 0u
                     && under.getLastDiagnostic().cause
                            == DRW::OperationCause::ResourceLimit
                     && under.getLastDiagnostic().code
                            == "dxf-retained-byte-budget",
                 "one-byte-under empty raw-carrier admission rejects before callback publication");
    };

    verify("0\nSECTION\n2\nOBJECTS\n0\nEMPTY123\n"
           "0\nENDSEC\n0\nEOF\n", false, 8u);
    verify("0\nSECTION\n2\nENTITIES\n0\nEMPTY123\n"
           "0\nENDSEC\n0\nEOF\n", true, 8u);
}

void testDxfModernCompatibleTextWriterPassThrough(TestContext& t) {
    const std::string value = u8"Résumé 🧭 \\U+0041";
    for (const char* version : {"AC1021", "AC1032"}) {
        for (const bool binary : {false, true}) {
            std::ostringstream output(std::ios::out | std::ios::binary);
            std::unique_ptr<dxfWriter> writer = binary
                ? std::unique_ptr<dxfWriter>(new dxfWriterBinary(&output))
                : std::unique_ptr<dxfWriter>(new dxfWriterAscii(&output));
            writer->setVersion(version, true);
            writer->setCodePage("ANSI_1252");
            const bool wrote = writer->writeUtf8String(1, value);
            t.expect(wrote && !writer->hasWriteError(),
                     "compatible R2007+ writer emits modern UTF-8 text");

            std::istringstream input(output.str(), std::ios::in | std::ios::binary);
            std::unique_ptr<dxfReader> reader = binary
                ? std::unique_ptr<dxfReader>(new dxfReaderBinary(&input))
                : std::unique_ptr<dxfReader>(new dxfReaderAscii(&input));
            reader->setVersion(version, true);
            reader->setCodePage("ANSI_1252");
            int code = 0;
            t.expect(reader->readRec(&code) && code == 1
                         && reader->getRawValue() == value,
                     "compatible R2007+ ASCII/Binary output is byte-identical UTF-8");
        }
    }

    // The lossless policy must not take the no-conversion fast path: it quotes
    // a semantic backslash that would otherwise be interpreted as CIF text.
    std::ostringstream strictOutput(std::ios::out | std::ios::binary);
    dxfWriterAscii strictWriter(&strictOutput);
    strictWriter.setVersion("AC1021", true);
    strictWriter.setTextWritePolicy(DRW::DxfTextWritePolicy::RequireLossless);
    t.expect(strictWriter.writeUtf8String(1, "prefix\\U+0041suffix"),
             "strict modern text writer keeps semantic quoting enabled");
    std::istringstream strictInput(strictOutput.str());
    dxfReaderAscii strictReader(&strictInput);
    strictReader.setVersion("AC1021", true);
    int strictCode = 0;
    t.expect(strictReader.readRec(&strictCode) && strictCode == 1
                 && strictReader.getRawValue() == "prefix\\U+005CU+0041suffix",
             "strict modern text output retains the quoted wire spelling");

    // Legacy output still requires its configured single-byte conversion.
    std::ostringstream legacyOutput(std::ios::out | std::ios::binary);
    dxfWriterAscii legacyWriter(&legacyOutput);
    legacyWriter.setVersion("AC1018", true);
    legacyWriter.setCodePage("ANSI_1252");
    t.expect(legacyWriter.writeUtf8String(1, u8"café"),
             "legacy compatible output still uses its codepage converter");
    std::istringstream legacyInput(legacyOutput.str());
    dxfReaderAscii legacyReader(&legacyInput);
    legacyReader.setVersion("AC1018", true);
    legacyReader.setCodePage("ANSI_1252");
    int legacyCode = 0;
    t.expect(legacyReader.readRec(&legacyCode) && legacyCode == 1
                 && legacyReader.getRawValue() == std::string("caf\xE9", 4u),
             "legacy compatible output preserves CP1252 wire bytes");
}

void testDxfModernCompatibleMTextNewlineOverlay(TestContext& t) {
    const std::vector<std::pair<int, std::string>> expected {
        {3, "A\\P"}, {3, "B\\P"}, {1, "C"}
    };
    for (const bool binary : {false, true}) {
        std::ostringstream output(std::ios::out | std::ios::binary);
        std::unique_ptr<dxfWriter> writer = binary
            ? std::unique_ptr<dxfWriter>(new dxfWriterBinary(&output))
            : std::unique_ptr<dxfWriter>(new dxfWriterAscii(&output));
        writer->setVersion("AC1021", true);
        t.expect(writer->writeUtf8MTextChunks("A\nB\r\nC", 3, 1, 3, 3)
                     && !writer->hasWriteError(),
                 "modern compatible MTEXT maps LF and CRLF into bounded chunks");

        std::istringstream input(output.str(), std::ios::in | std::ios::binary);
        std::unique_ptr<dxfReader> reader = binary
            ? std::unique_ptr<dxfReader>(new dxfReaderBinary(&input))
            : std::unique_ptr<dxfReader>(new dxfReaderAscii(&input));
        reader->setVersion("AC1021", true);
        std::vector<std::pair<int, std::string>> actual;
        int code = 0;
        while (reader->readRec(&code))
            actual.emplace_back(code, reader->getRawValue());
        t.expect(actual == expected,
                 "modern compatible MTEXT preserves ASCII/Binary chunk boundaries and order");

        std::ostringstream unicodeOutput(std::ios::out | std::ios::binary);
        dxfWriterAscii unicodeWriter(&unicodeOutput);
        unicodeWriter.setVersion("AC1032", true);
        t.expect(unicodeWriter.writeUtf8MTextChunks(u8"é\nB", 3, 1, 3, 2),
                 "modern compatible MTEXT keeps a multibyte scalar intact at a chunk edge");
        std::istringstream unicodeInput(unicodeOutput.str());
        dxfReaderAscii unicodeReader(&unicodeInput);
        unicodeReader.setVersion("AC1032", true);
        int unicodeCode = 0;
        t.expect(unicodeReader.readRec(&unicodeCode) && unicodeCode == 3
                     && unicodeReader.getRawValue() == u8"é\\"
                     && unicodeReader.readRec(&unicodeCode) && unicodeCode == 3
                     && unicodeReader.getRawValue() == "P"
                     && unicodeReader.readRec(&unicodeCode) && unicodeCode == 1
                     && unicodeReader.getRawValue() == "B",
                 "multibyte scalar and normalized paragraph marker retain exact chunk sequence");

        std::ostringstream invalidOutput(std::ios::out | std::ios::binary);
        dxfWriterAscii invalidWriter(&invalidOutput);
        invalidWriter.setVersion("AC1021", true);
        t.expect(!invalidWriter.writeUtf8MTextChunks("A\rB", 3, 1, 250, 250)
                     && invalidOutput.str().empty()
                     && invalidWriter.textFailure()
                            == dxfWriter::TextFailure::UnsafeRecordText,
                 "lone CR remains rejected before any MTEXT group is emitted");
    }

    const std::string modernText = u8"Résumé 🧭";
    for (const char* version : {"AC1021", "AC1032"}) {
        for (const bool binary : {false, true}) {
            std::ostringstream output(std::ios::out | std::ios::binary);
            std::unique_ptr<dxfWriter> writer = binary
                ? std::unique_ptr<dxfWriter>(new dxfWriterBinary(&output))
                : std::unique_ptr<dxfWriter>(new dxfWriterAscii(&output));
            writer->setVersion(version, true);
            t.expect(writer->writeUtf8MTextChunks(modernText, 3, 1, 250, 250),
                     "modern compatible MTEXT passes non-ASCII UTF-8 scalars without conversion loss");
            std::istringstream input(output.str(),
                                     std::ios::in | std::ios::binary);
            std::unique_ptr<dxfReader> reader = binary
                ? std::unique_ptr<dxfReader>(new dxfReaderBinary(&input))
                : std::unique_ptr<dxfReader>(new dxfReaderAscii(&input));
            reader->setVersion(version, true);
            int code = 0;
            t.expect(reader->readRec(&code) && code == 1
                         && reader->getRawValue() == modernText,
                     "modern compatible MTEXT emits byte-identical multibyte UTF-8 without line breaks");
        }
    }

    struct EquivalenceCase {
        const char* source;
        std::size_t maxBytes;
        std::size_t maxCharacters;
    };
    const EquivalenceCase equivalenceCases[] = {
        {"A\nB\r\nC", 3u, 3u},
        {u8"é\nB", 3u, 2u},
        {"A\r\nB\n", 2u, 2u},
        {"AB\nCD", 1u, 1u},
        {"A\n", 2u, 1u},
        {u8"é\r\nX\nY", 3u, 2u}
    };
    for (const EquivalenceCase& row : equivalenceCases) {
        std::string normalized;
        for (std::size_t offset = 0; row.source[offset] != '\0'; ++offset) {
            if (row.source[offset] == '\r') {
                t.expect(row.source[offset + 1u] == '\n',
                         "equivalence matrix contains only valid CRLF pairs");
                ++offset;
                normalized += "\\P";
            } else if (row.source[offset] == '\n') {
                normalized += "\\P";
            } else {
                normalized.push_back(row.source[offset]);
            }
        }
        for (const bool binary : {false, true}) {
            std::ostringstream overlaid(std::ios::out | std::ios::binary);
            std::unique_ptr<dxfWriter> overlaidWriter = binary
                ? std::unique_ptr<dxfWriter>(new dxfWriterBinary(&overlaid))
                : std::unique_ptr<dxfWriter>(new dxfWriterAscii(&overlaid));
            overlaidWriter->setVersion("AC1021", true);
            const bool overlaidOk = overlaidWriter->writeUtf8MTextChunks(
                row.source, 3, 1, row.maxBytes, row.maxCharacters);

            std::ostringstream reference(std::ios::out | std::ios::binary);
            std::unique_ptr<dxfWriter> referenceWriter = binary
                ? std::unique_ptr<dxfWriter>(new dxfWriterBinary(&reference))
                : std::unique_ptr<dxfWriter>(new dxfWriterAscii(&reference));
            referenceWriter->setVersion("AC1021", true);
            const bool referenceOk = referenceWriter->writeUtf8MTextChunks(
                normalized, 3, 1, row.maxBytes, row.maxCharacters);
            t.expect(overlaidOk == referenceOk
                         && overlaid.str() == reference.str(),
                     "lazy newline overlay matches normalized-input chunking byte-for-byte");
        }
    }
}

void testDxfGeoDataModernTextPreflightView(TestContext& t) {
    using Policy = DRW::DxfTextWritePolicy;
    struct Case {
        const char* version;
        std::string source;
        std::string expectedWire;
        Policy policy;
        bool expectedWrite;
    };
    std::string cp1252Text;
    for (int i = 0; i < 128; ++i)
        cp1252Text += u8"é";
    std::string cp1252Wire(128u, static_cast<char>(0xE9));
    const Case cases[] = {
        {"AC1021", std::string(255u, 'M'), std::string(255u, 'M'),
         Policy::Compatible, true},
        {"AC1021", std::string(256u, 'M'), {}, Policy::Compatible, false},
        {"AC1021", std::string(255u, 'S'), std::string(255u, 'S'),
         Policy::RequireLossless, true},
        {"AC1021", std::string(256u, 'S'), {}, Policy::RequireLossless, false},
        {"AC1018", cp1252Text, cp1252Wire, Policy::Compatible, true},
        {"AC1018", std::string(256u, 'L'), {}, Policy::Compatible, false}
    };

    for (const Case& item : cases) {
        for (const bool binary : {false, true}) {
            std::ostringstream output(std::ios::out | std::ios::binary);
            dxfRW codec(nullptr);
            codec.version = std::string(item.version) == "AC1018"
                ? DRW::AC1018 : DRW::AC1021;
            codec.binFile = binary;
            codec.writer = binary
                ? std::unique_ptr<dxfWriter>(new dxfWriterBinary(&output))
                : std::unique_ptr<dxfWriter>(new dxfWriterAscii(&output));
            codec.writer->setVersion(item.version, true);
            codec.writer->setTextWritePolicy(item.policy);

            DRW_GeoData geo;
            geo.m_version = 1;
            geo.handle = 0x700u;
            geo.parentHandle = 0x2u;
            geo.m_coordinateSystemDefinition = item.source;
            const bool written = codec.writeGeoData(&geo);
            t.expect(written == item.expectedWrite,
                     "GEODATA text admission keeps encoded-byte boundaries across policy/version");
            if (!item.expectedWrite) {
                t.expect(output.str().empty(),
                         "rejected GEODATA text emits no partial object");
                continue;
            }

            std::istringstream input(output.str(),
                                     std::ios::in | std::ios::binary);
            std::unique_ptr<dxfReader> reader = binary
                ? std::unique_ptr<dxfReader>(new dxfReaderBinary(&input))
                : std::unique_ptr<dxfReader>(new dxfReaderAscii(&input));
            reader->setVersion(item.version, true);
            std::string actualWire;
            bool foundDefinition = false;
            int code = 0;
            while (reader->readRec(&code)) {
                if (code == 301) {
                    actualWire = reader->getRawValue();
                    foundDefinition = true;
                }
            }
            t.expect(foundDefinition && actualWire == item.expectedWire,
                     "GEODATA definition wire bytes match modern identity or legacy conversion");
        }
    }

    const std::string longDefinition(520u, 'D');
    const std::vector<std::pair<int, std::string>> expectedChunks = {
        {303, std::string(255u, 'D')},
        {303, std::string(255u, 'D')},
        {301, std::string(10u, 'D')}
    };
    const auto checkDefinitionChunks = [&t](
            const char* version, bool binary, Policy policy,
            const std::string& source,
            const std::vector<std::pair<int, std::string>>& expected,
            const char* label) {
        std::ostringstream output(std::ios::out | std::ios::binary);
        dxfRW codec(nullptr);
        codec.version = std::string(version) == "AC1032"
            ? DRW::AC1032 : DRW::AC1021;
        codec.binFile = binary;
        codec.writer = binary
            ? std::unique_ptr<dxfWriter>(new dxfWriterBinary(&output))
            : std::unique_ptr<dxfWriter>(new dxfWriterAscii(&output));
        codec.writer->setVersion(version, true);
        codec.writer->setTextWritePolicy(policy);

        DRW_GeoData geo;
        geo.m_version = 2;
        geo.handle = 0x701u;
        geo.parentHandle = 0x2u;
        geo.m_coordinateSystemDefinition = source;
        const bool wroteGeo = codec.writeGeoData(&geo);
        const bool wroteSentinel = wroteGeo
            && codec.writer->writeString(0, "FOLLOWING");

        std::istringstream input(output.str(),
                                 std::ios::in | std::ios::binary);
        std::unique_ptr<dxfReader> reader = binary
            ? std::unique_ptr<dxfReader>(new dxfReaderBinary(&input))
            : std::unique_ptr<dxfReader>(new dxfReaderAscii(&input));
        reader->setVersion(version, true);
        std::vector<std::pair<int, std::string>> actual;
        bool sawSentinel = false;
        int code = 0;
        while (reader->readRec(&code)) {
            const std::string value = reader->getRawValue();
            if (code == 303 || code == 301)
                actual.emplace_back(code, value);
            if (code == 0 && value == "FOLLOWING") {
                sawSentinel = true;
                break;
            }
        }
        t.expect(wroteGeo && wroteSentinel && actual == expected
                     && sawSentinel
                     && geo.m_coordinateSystemDefinition == source,
                 label);
    };

    for (const char* version : {"AC1021", "AC1032"}) {
        for (const bool binary : {false, true}) {
            checkDefinitionChunks(version, binary, Policy::Compatible,
                                  longDefinition, expectedChunks,
                                  "GEODATA v2 borrows source and 255-byte chunk views with exact framing");
            checkDefinitionChunks(version, binary, Policy::RequireLossless,
                                  longDefinition, expectedChunks,
                                  "strict GEODATA v2 chunking preserves ordered continuation and final groups");
            for (const Policy policy : {Policy::Compatible,
                                        Policy::RequireLossless}) {
                const std::string policyName = policy == Policy::Compatible
                    ? "compatible" : "strict";
                const std::string newlineLabel =
                    "GEODATA " + policyName
                    + " writer preserves semantic newlines ("
                    + version + (binary ? ", Binary)" : ", ASCII)");
                checkDefinitionChunks(
                    version, binary, policy, "Alpha\nBeta\nGamma",
                    {{301, binary ? "Alpha\nBeta\nGamma" : "Alpha^JBeta^JGamma"}},
                    newlineLabel.c_str());
                checkDefinitionChunks(
                    version, binary, policy,
                    std::string(254u, 'A') + "\n" + std::string(20u, 'B'),
                    binary
                        ? std::vector<std::pair<int, std::string>>{
                            {303, std::string(254u, 'A') + "\n"},
                            {301, std::string(20u, 'B')}}
                        : std::vector<std::pair<int, std::string>>{
                            {303, std::string(254u, 'A')},
                            {301, "^J" + std::string(20u, 'B')}},
                    (newlineLabel + " at the 255-byte boundary").c_str());
                checkDefinitionChunks(
                    version, binary, policy,
                    std::string(254u, 'A') + "^J\n" + std::string(20u, 'B'),
                    binary
                        ? std::vector<std::pair<int, std::string>>{
                            {303, std::string(254u, 'A') + "^"},
                            {301, "J\n" + std::string(20u, 'B')}}
                        : std::vector<std::pair<int, std::string>>{
                            {303, std::string(254u, 'A')},
                            {301, "^ J^J" + std::string(20u, 'B')}},
                    (newlineLabel + " with literal caret-J at the chunk boundary").c_str());
            }
        }
    }
}
}
