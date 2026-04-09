#pragma once
#include <JuceHeader.h>
#include "VoicingMatrix.h"

/**
 * An editable 4×12 grid showing the voicing offsets for one chord type.
 *
 * Columns  = 12 intervals (R, b9, 2/9, …, maj7)
 * Rows     = 4 voices (V1, V2, V3, V4)
 *
 * Single-clicking a cell opens an inline TextEditor.
 * Pressing Enter or clicking away commits the change and calls onMatrixChanged().
 *
 * The currently displayed voicing type is controlled by setDisplayedType().
 */
class VoicingTableEditor  : public juce::Component,
                             public juce::TableListBoxModel
{
public:
    /** Called after the user commits any cell edit. */
    std::function<void()> onMatrixChanged;

    explicit VoicingTableEditor(VoicingMatrix& matrix);
    ~VoicingTableEditor() override;

    /** Switch to showing a different voicing type (clamped to valid range). */
    void setDisplayedType(int typeIndex);

    /** Refresh the display after the matrix was changed externally. */
    void refresh();

    // ── Component ─────────────────────────────────────────────────────────
    void resized() override;
    void paint(juce::Graphics& g) override;

    // ── TableListBoxModel ─────────────────────────────────────────────────
    int  getNumRows() override { return VoicingMatrix::NUM_VOICES; }

    void paintRowBackground(juce::Graphics&, int rowNumber,
                            int w, int h, bool isSelected) override;

    void paintCell(juce::Graphics&, int rowNumber, int columnId,
                   int w, int h, bool isSelected) override;

    juce::Component* refreshComponentForCell(int rowNumber, int columnId,
                                              bool isSelected,
                                              juce::Component* existingComponent) override;

private:
    VoicingMatrix& matrix;
    int            displayedType = 0;

    juce::TableListBox table;

    /**
     * One of these lives in every data cell (columns 1–12, all 4 rows).
     * Click to edit inline.
     */
    class CellComponent : public juce::Component
    {
    public:
        std::function<void(int row, int interval, int voice, int value)> onCommit;

        CellComponent();

        void bind(VoicingMatrix* m, int type, int intervalIdx, int voiceIdx);

        void mouseDown(const juce::MouseEvent&) override;
        void paint(juce::Graphics& g) override;
        void resized() override;

    private:
        void startEdit();
        void commitEdit();

        VoicingMatrix* matrix   = nullptr;
        int            type     = 0;
        int            interval = 0;
        int            voice    = 0;

        juce::TextEditor editor;
        bool             editing = false;
    };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(VoicingTableEditor)
};
