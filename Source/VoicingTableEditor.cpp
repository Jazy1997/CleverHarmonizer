#include "VoicingTableEditor.h"

// ─────────────────────────── local colours ───────────────────────────────────
static constexpr juce::uint32 C_BG_EVEN  = 0xffd8d4cb;
static constexpr juce::uint32 C_BG_ODD   = 0xffccc8bf;
static constexpr juce::uint32 C_ACCENT   = 0xff3a6090;
static constexpr juce::uint32 C_CYAN     = 0xff161210;   // dark text on light bg
static constexpr juce::uint32 C_DIM      = 0xff4a4640;
static constexpr juce::uint32 C_HEADER   = 0xff9a9690;
static constexpr juce::uint32 C_SELECTED = 0xff5a80b0;
static constexpr juce::uint32 C_BORDER   = 0xffaaa89f;

// ─────────────────────────── CellComponent ───────────────────────────────────

VoicingTableEditor::CellComponent::CellComponent()
{
    addChildComponent(editor);

    editor.setInputRestrictions(5, "-0123456789");
    editor.setColour(juce::TextEditor::backgroundColourId, juce::Colour(C_HEADER));
    editor.setColour(juce::TextEditor::textColourId,       juce::Colour(C_CYAN));
    editor.setColour(juce::TextEditor::outlineColourId,    juce::Colour(C_ACCENT));
    editor.setJustification(juce::Justification::centred);
    editor.setFont(juce::Font(juce::FontOptions().withHeight(13.0f)));

    editor.onReturnKey = [this] { commitEdit(); };
    editor.onFocusLost = [this] { commitEdit(); };
}

void VoicingTableEditor::CellComponent::bind(VoicingMatrix* m,
                                               int t, int i, int v)
{
    matrix   = m;
    type     = t;
    interval = i;
    voice    = v;
    editing  = false;
    editor.setVisible(false);
    repaint();
}

void VoicingTableEditor::CellComponent::mouseDown(const juce::MouseEvent&)
{
    startEdit();
}

void VoicingTableEditor::CellComponent::startEdit()
{
    if (!matrix || editing) return;
    editing = true;
    int currentVal = matrix->getOffset(type, interval, voice);
    editor.setText(juce::String(currentVal), false);
    editor.setVisible(true);
    editor.setBounds(getLocalBounds().reduced(2));
    editor.selectAll();
    editor.grabKeyboardFocus();
    repaint();
}

void VoicingTableEditor::CellComponent::commitEdit()
{
    if (!matrix || !editing) return;
    editing = false;
    int newVal = editor.getText().getIntValue();
    matrix->setOffset(type, interval, voice, newVal);
    editor.setVisible(false);
    repaint();
    if (onCommit) onCommit(voice, interval, voice, newVal);
}

void VoicingTableEditor::CellComponent::paint(juce::Graphics& g)
{
    if (editing) return; // TextEditor draws itself

    if (!matrix) return;
    int value = matrix->getOffset(type, interval, voice);

    // Background — alternate by voice
    g.fillAll(juce::Colour(voice % 2 == 0 ? C_BG_EVEN : C_BG_ODD));

    // Value text — brightness scales with magnitude
    float intensity = juce::jmap(static_cast<float>(std::abs(value)),
                                 0.0f, 14.0f, 0.35f, 1.0f);
    g.setColour(juce::Colour(C_CYAN).withAlpha(intensity));
    g.setFont(juce::Font(juce::FontOptions().withHeight(13.0f)));
    g.drawText(juce::String(value), getLocalBounds(), juce::Justification::centred);

    // Cell border
    g.setColour(juce::Colour(C_BORDER));
    g.drawRect(getLocalBounds(), 1);
}

void VoicingTableEditor::CellComponent::resized()
{
    if (editing)
        editor.setBounds(getLocalBounds().reduced(2));
}

// ─────────────────────────── VoicingTableEditor ──────────────────────────────

VoicingTableEditor::VoicingTableEditor(VoicingMatrix& m)
    : matrix(m), table("VoicingTable", this)
{
    addAndMakeVisible(table);

    table.setColour(juce::ListBox::backgroundColourId, juce::Colour(C_BG_EVEN));

    // Column 0: row label (V1-V4), painted by paintCell
    table.getHeader().addColumn("", 0, 34, 34, 34,
                                juce::TableHeaderComponent::notResizableOrSortable);

    // Columns 1–12: one per interval, use INTERVAL_NAMES
    for (int i = 0; i < VoicingMatrix::NUM_INTERVALS; ++i)
        table.getHeader().addColumn(VoicingMatrix::INTERVAL_NAMES[i], i + 1, 44, 32, 64);

    table.getHeader().setColour(juce::TableHeaderComponent::backgroundColourId,
                                juce::Colour(C_HEADER));
    table.getHeader().setColour(juce::TableHeaderComponent::textColourId,
                                juce::Colour(C_CYAN));
    table.getHeader().setStretchToFitActive(true);
    table.setHeaderHeight(24);
    table.setRowHeight(28);
    table.setMultipleSelectionEnabled(false);
}

VoicingTableEditor::~VoicingTableEditor() = default;

void VoicingTableEditor::setDisplayedType(int typeIndex)
{
    const int maxIdx = matrix.getNumTypes() - 1;
    if (maxIdx < 0)
    {
        displayedType = 0;
    }
    else
    {
        displayedType = juce::jlimit(0, maxIdx, typeIndex);
    }
    table.updateContent();
    repaint();
}

void VoicingTableEditor::refresh()
{
    table.updateContent();
    repaint();
}

void VoicingTableEditor::resized()
{
    table.setBounds(getLocalBounds());
}

void VoicingTableEditor::paint(juce::Graphics& g)
{
    g.fillAll(juce::Colour(C_BG_EVEN));
}

// ── TableListBoxModel ─────────────────────────────────────────────────────────

void VoicingTableEditor::paintRowBackground(juce::Graphics& g, int rowNumber,
                                              int /*w*/, int /*h*/, bool isSelected)
{
    g.fillAll(isSelected ? juce::Colour(C_SELECTED)
                         : juce::Colour(rowNumber % 2 == 0 ? C_BG_EVEN : C_BG_ODD));
}

void VoicingTableEditor::paintCell(juce::Graphics& g, int rowNumber, int columnId,
                                    int w, int h, bool /*isSelected*/)
{
    // Only the row-label column (0) is painted here.
    if (columnId != 0) return;

    g.setFont(juce::Font(juce::FontOptions().withHeight(13.0f).withStyle("Bold")));
    g.setColour(juce::Colour(C_ACCENT));
    g.drawText(juce::String("V") + juce::String(rowNumber + 1),
               0, 0, w, h, juce::Justification::centred);
}

juce::Component* VoicingTableEditor::refreshComponentForCell(
    int rowNumber, int columnId, bool /*isSelected*/,
    juce::Component* existingComponent)
{
    if (columnId == 0)
    {
        delete existingComponent;
        return nullptr;
    }

    auto* cell = dynamic_cast<CellComponent*>(existingComponent);
    if (!cell)
    {
        delete existingComponent;
        cell = new CellComponent();
    }

    int intervalIdx = columnId - 1;
    cell->bind(&matrix, displayedType, intervalIdx, rowNumber);

    cell->onCommit = [this](int /*row*/, int /*interval*/, int /*voice*/, int /*value*/)
    {
        if (onMatrixChanged) onMatrixChanged();
        table.repaint();
    };

    return cell;
}
