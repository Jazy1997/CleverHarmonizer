#pragma once
#include <JuceHeader.h>
#include <array>
#include <string>
#include <vector>

/**
 * Dynamic voicing lookup table.
 *
 * Stores N chord types (user-editable), each with 12 intervals × 4 voices.
 * Types can be added, removed, and renamed at run-time from the UI.
 *
 * Interval index (column) semantics — same as the Max patch:
 *   0=R  1=b9  2=2/9  3=#9/b3  4=3  5=4  6=#4/b5  7=5  8=#5/b13  9=6  10=b7  11=maj7
 */
class VoicingMatrix
{
public:
    static constexpr int NUM_INTERVALS = 12;
    static constexpr int NUM_VOICES    = 4;
    static constexpr int MAX_TYPES     = 16; // maximum number of chord types

    static const char* const INTERVAL_NAMES[NUM_INTERVALS];  // "R","b9","2/9",...

    // ── Chord type data ───────────────────────────────────────────────────
    struct ChordType
    {
        std::string name;
        int offsets[NUM_INTERVALS][NUM_VOICES]{};
    };

    VoicingMatrix();

    // ── Type management ───────────────────────────────────────────────────
    int  getNumTypes()                           const noexcept { return static_cast<int>(types.size()); }
    const std::string& getTypeName(int idx)      const noexcept { return types[static_cast<size_t>(idx)].name; }
    void setTypeName(int idx, const std::string& name);

    /**
     * Append a new type with the given name, all offsets defaulting to
     * -3,-6,-9,-12 (a standard drop-voicing template).
     * Does nothing if MAX_TYPES would be exceeded.
     */
    void addType(const std::string& name);

    /** Remove type at idx.  Clamps if out of range. */
    void removeType(int idx);

    // ── Cell access ───────────────────────────────────────────────────────
    std::array<int, NUM_VOICES> lookup(int type, int interval) const noexcept;
    void setOffset(int type, int interval, int voice, int value) noexcept;
    int  getOffset(int type, int interval, int voice)           const noexcept;

    // ── Defaults ─────────────────────────────────────────────────────────
    void loadDefaults(); // 4 standard types: maj7, -7, 7, Barry Harris

    // ── CSV I/O ───────────────────────────────────────────────────────────
    /**
     * Import from CSV.
     * Row format:  type_name,"v1,v2,v3,v4","v1,v2,v3,v4",...   (12 cells)
     * If the type name matches an existing type, that type is updated.
     * Otherwise a new type is appended (up to MAX_TYPES).
     * Returns true if at least one row was successfully parsed.
     */
    bool importFromCSV(const juce::String& content);

    /** Export all types to CSV. */
    juce::String exportToCSV() const;

    // ── Preset serialisation ──────────────────────────────────────────────
    void saveToValueTree  (juce::ValueTree& parent) const;
    void loadFromValueTree(const juce::ValueTree& parent);

private:
    std::vector<ChordType> types;
};
