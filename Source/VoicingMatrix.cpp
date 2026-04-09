#include "VoicingMatrix.h"
#include <cstring>
#include <algorithm>

// ─────────────────────────── static names ────────────────────────────────────

const char* const VoicingMatrix::INTERVAL_NAMES[12] =
{
    "R", "b9", "2/9", "#9/b3", "3", "4", "#4/b5", "5", "#5/b13", "6", "b7", "maj7"
};

// ─────────────────────────── default voicing data ────────────────────────────
// Sources: MetaHarmony CSV (maj7, -7) + Joystick CSV (7, Barry)

static const int DEF_MAJ7[12][4] =
{
    { -5, -8,-10,-12 },   // 0  R
    { -3, -6, -9,-12 },   // 1  b9
    { -2, -7,-10,-12 },   // 2  2/9
    { -3, -6, -9,-12 },   // 3  #9/b3
    { -2, -4, -9,-12 },   // 4  3
    { -1, -5,-10,-12 },   // 5  4
    { -3, -6, -9,-12 },   // 6  #4/b5
    { -3, -5, -7,-12 },   // 7  5
    { -4, -6, -8,-12 },   // 8  #5/b13
    { -2, -5, -9,-12 },   // 9  6
    { -3, -6, -9,-12 },   // 10 b7
    { -4, -7, -9,-11 },   // 11 maj7
};

static const int DEF_MIN7[12][4] =
{
    { -1, -5, -9,-12 },   // 0  R
    { -3, -6, -9,-12 },   // 1  b9
    { -2, -6, -7,-11 },   // 2  2/9
    { -2, -5, -7, -9 },   // 3  #9/b3
    { -3, -6, -9,-12 },   // 4  3
    { -2, -5,-10,-12 },   // 5  4
    { -3, -6, -9,-12 },   // 6  #4/b5
    { -4, -7, -8,-12 },   // 7  5
    { -1, -5, -6,-12 },   // 8  #5/b13
    { -2, -6, -9,-12 },   // 9  6
    { -3, -7, -8,-10 },   // 10 b7
    { -4, -8, -9,-11 },   // 11 maj7
};

static const int DEF_DOM7[12][4] =
{
    { -2, -5, -8,-12 },   // 0  R
    { -3, -6, -9,-13 },   // 1  b9
    { -4, -7,-10,-14 },   // 2  2/9
    { -3, -5, -8,-11 },   // 3  #9/b3
    { -2, -4, -6, -9 },   // 4  3
    { -3, -5, -7,-10 },   // 5  4
    { -2, -5, -6, -8 },   // 6  #4/b5
    { -3, -7, -9,-12 },   // 7  5
    { -4, -5, -8,-10 },   // 8  #5/b13
    { -2, -5, -9,-11 },   // 9  6
    { -3, -6, -8,-10 },   // 10 b7
    { -3, -6, -9,-12 },   // 11 maj7
};

static const int DEF_BARRY[12][4] =
{
    { -3, -5, -8,-12 },   // 0  R
    { -3, -6, -9,-12 },   // 1  b9
    { -3, -6, -9,-12 },   // 2  2/9
    { -3, -6, -9,-12 },   // 3  #9/b3
    { -4, -7, -9,-12 },   // 4  3
    { -3, -6, -9,-12 },   // 5  4
    { -3, -6, -9,-12 },   // 6  #4/b5
    { -3, -7,-10,-12 },   // 7  5
    { -3, -6, -9,-12 },   // 8  #5/b13
    { -2, -5, -9,-12 },   // 9  6
    { -3, -6, -9,-12 },   // 10 b7
    { -3, -6, -9,-12 },   // 11 maj7
};

// ─────────────────────────── helpers ─────────────────────────────────────────

static void fillDefault(VoicingMatrix::ChordType& ct)
{
    for (int i = 0; i < VoicingMatrix::NUM_INTERVALS; ++i)
        for (int v = 0; v < VoicingMatrix::NUM_VOICES; ++v)
            ct.offsets[i][v] = (v == 0 ? -3 : (v == 1 ? -6 : (v == 2 ? -9 : -12)));
}

static void copyData(VoicingMatrix::ChordType& ct, const int src[12][4])
{
    for (int i = 0; i < 12; ++i)
        for (int v = 0; v < 4; ++v)
            ct.offsets[i][v] = src[i][v];
}

// ─────────────────────────── constructor ─────────────────────────────────────

VoicingMatrix::VoicingMatrix()
{
    loadDefaults();
}

// ─────────────────────────── defaults ────────────────────────────────────────

void VoicingMatrix::loadDefaults()
{
    types.clear();
    types.reserve(4);

    {   ChordType ct; ct.name = "maj7";  copyData(ct, DEF_MAJ7);  types.push_back(ct); }
    {   ChordType ct; ct.name = "-7";    copyData(ct, DEF_MIN7);  types.push_back(ct); }
    {   ChordType ct; ct.name = "7";     copyData(ct, DEF_DOM7);  types.push_back(ct); }
    {   ChordType ct; ct.name = "Barry"; copyData(ct, DEF_BARRY); types.push_back(ct); }
}

// ─────────────────────────── type management ─────────────────────────────────

void VoicingMatrix::setTypeName(int idx, const std::string& name)
{
    if (idx >= 0 && idx < getNumTypes())
        types[static_cast<size_t>(idx)].name = name;
}

void VoicingMatrix::addType(const std::string& name)
{
    if (getNumTypes() >= MAX_TYPES) return;
    ChordType ct;
    ct.name = name;
    fillDefault(ct);
    types.push_back(ct);
}

void VoicingMatrix::removeType(int idx)
{
    if (idx < 0 || idx >= getNumTypes()) return;
    types.erase(types.begin() + idx);
}

// ─────────────────────────── cell access ─────────────────────────────────────

std::array<int, VoicingMatrix::NUM_VOICES>
VoicingMatrix::lookup(int type, int interval) const noexcept
{
    type     = juce::jlimit(0, getNumTypes()    - 1, type);
    interval = juce::jlimit(0, NUM_INTERVALS - 1, interval);
    const auto& t = types[static_cast<size_t>(type)];
    return { t.offsets[interval][0], t.offsets[interval][1],
             t.offsets[interval][2], t.offsets[interval][3] };
}

void VoicingMatrix::setOffset(int type, int interval, int voice, int value) noexcept
{
    if (type < 0 || type >= getNumTypes())         return;
    if (interval < 0 || interval >= NUM_INTERVALS) return;
    if (voice < 0 || voice >= NUM_VOICES)          return;
    types[static_cast<size_t>(type)].offsets[interval][voice] = value;
}

int VoicingMatrix::getOffset(int type, int interval, int voice) const noexcept
{
    if (type < 0 || type >= getNumTypes())         return 0;
    if (interval < 0 || interval >= NUM_INTERVALS) return 0;
    if (voice < 0 || voice >= NUM_VOICES)          return 0;
    return types[static_cast<size_t>(type)].offsets[interval][voice];
}

// ─────────────────────────── CSV import ──────────────────────────────────────

static bool parseFourInts(const juce::String& cell, int out[4])
{
    juce::String s = cell.trimCharactersAtStart("\" ").trimCharactersAtEnd("\" ");
    juce::StringArray parts;
    parts.addTokens(s, ",", "");
    if (parts.size() < 4) return false;
    for (int i = 0; i < 4; i++)
        out[i] = parts[i].trim().getIntValue();
    return true;
}

bool VoicingMatrix::importFromCSV(const juce::String& content)
{
    juce::StringArray rows;
    rows.addLines(content);
    bool anyLoaded = false;

    for (const auto& row : rows)
    {
        if (row.trim().isEmpty()) continue;

        // Manual split respecting quoted cells
        juce::StringArray cells;
        bool inQuote = false;
        juce::String current;
        for (auto ch : row)
        {
            if (ch == '"')        { inQuote = !inQuote; }
            else if (ch == ',' && !inQuote) { cells.add(current); current.clear(); }
            else current += ch;
        }
        cells.add(current);

        if (cells.size() < 13) continue;

        juce::String label = cells[0].trim();
        if (label.isEmpty() || label == "x" || label == "x+1") continue; // header rows

        // Find or create the type
        int typeIdx = -1;
        for (int t = 0; t < getNumTypes(); ++t)
            if (juce::String(types[static_cast<size_t>(t)].name) == label) { typeIdx = t; break; }

        if (typeIdx < 0)
        {
            if (getNumTypes() >= MAX_TYPES) continue;
            addType(label.toStdString());
            typeIdx = getNumTypes() - 1;
        }

        for (int i = 0; i < NUM_INTERVALS; ++i)
        {
            int vals[4] = {};
            if (parseFourInts(cells[1 + i], vals))
                for (int v = 0; v < NUM_VOICES; ++v)
                    types[static_cast<size_t>(typeIdx)].offsets[i][v] = vals[v];
        }
        anyLoaded = true;
    }
    return anyLoaded;
}

// ─────────────────────────── CSV export ──────────────────────────────────────

juce::String VoicingMatrix::exportToCSV() const
{
    juce::String out;
    out += ",";
    for (int i = 0; i < NUM_INTERVALS; ++i)
        out += juce::String(INTERVAL_NAMES[i]) + (i < NUM_INTERVALS - 1 ? "," : "\n");

    for (int t = 0; t < getNumTypes(); ++t)
    {
        out += juce::String(types[static_cast<size_t>(t)].name);
        for (int i = 0; i < NUM_INTERVALS; ++i)
        {
            out += ",\"";
            for (int v = 0; v < NUM_VOICES; ++v)
            {
                if (v > 0) out += ",";
                out += juce::String(types[static_cast<size_t>(t)].offsets[i][v]);
            }
            out += "\"";
        }
        out += "\n";
    }
    return out;
}

// ─────────────────────────── ValueTree serialisation ─────────────────────────

void VoicingMatrix::saveToValueTree(juce::ValueTree& parent) const
{
    juce::ValueTree vm("VoicingMatrix");
    for (int t = 0; t < getNumTypes(); ++t)
    {
        juce::ValueTree typeNode("ChordType");
        typeNode.setProperty("name", juce::String(types[static_cast<size_t>(t)].name), nullptr);
        for (int i = 0; i < NUM_INTERVALS; ++i)
        {
            juce::ValueTree intNode(juce::String("I") + juce::String(i));
            for (int v = 0; v < NUM_VOICES; ++v)
                intNode.setProperty(juce::String("v") + juce::String(v),
                                    types[static_cast<size_t>(t)].offsets[i][v], nullptr);
            typeNode.addChild(intNode, -1, nullptr);
        }
        vm.addChild(typeNode, -1, nullptr);
    }
    parent.addChild(vm, -1, nullptr);
}

void VoicingMatrix::loadFromValueTree(const juce::ValueTree& parent)
{
    auto vm = parent.getChildWithName("VoicingMatrix");
    if (!vm.isValid()) return;

    types.clear();
    for (int t = 0; t < vm.getNumChildren(); ++t)
    {
        auto typeNode = vm.getChild(t);
        if (!typeNode.isValid()) continue;

        ChordType ct;
        ct.name = typeNode.getProperty("name", "type" + juce::String(t)).toString().toStdString();

        for (int i = 0; i < NUM_INTERVALS; ++i)
        {
            auto intNode = typeNode.getChild(i);
            if (!intNode.isValid()) continue;
            for (int v = 0; v < NUM_VOICES; ++v)
                ct.offsets[i][v] = static_cast<int>(
                    intNode.getProperty(juce::String("v") + juce::String(v), 0));
        }
        types.push_back(ct);
    }

    if (types.empty()) loadDefaults();
}
