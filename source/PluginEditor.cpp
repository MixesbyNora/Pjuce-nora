#include "PluginEditor.h"

PluginEditor::PluginEditor (PluginProcessor& processorToUse, Edition edition)
    : AudioProcessorEditor (processorToUse), devTools (edition == Edition::dev), sizeMemory (processorToUse.getName()),
      wantedScale (sizeMemory.load()), savedScale (wantedScale), scale (wantedScale), frontPanel (processorToUse), parameterEditor (processorToUse),
      voicingPanel (processorToUse.getTransformerVoicing(), [&processorToUse] { return processorToUse.exportTransformerVoicing(); }),
      inputVoicingPanel (processorToUse.getInputTransformerVoicing(), [&processorToUse] { return processorToUse.exportTransformerVoicing (true); },
          "Input Transformer Voicing", "inputTransformerVoicingPanel", ModuleSpike::vtb9046LineInputC(), "VTB9046 line input"),
      tubeVoicingPanel (processorToUse.getTubeVoicing(), [&processorToUse] { return processorToUse.exportTubeVoicing(); },
          "Output Tube Voicing", "tubeVoicingPanel"),
      gainTubeVoicingPanel (processorToUse.getGainTubeVoicing(), [&processorToUse] { return processorToUse.exportGainTubeVoicing(); },
          "Gain Tube Voicing", "gainTubeVoicingPanel", false),
      detectorVoicingPanel (processorToUse.getDetectorVoicing(), [&processorToUse] { return processorToUse.exportDetectorVoicing(); },
          "Detector Voicing", "detectorVoicingPanel", false),
      unitVoicingPanel (processorToUse.getUnitVoicing(), [&processorToUse] { return processorToUse.exportUnitVoicing(); }),
      airVoicingPanel (processorToUse.getAirVoicing(), [&processorToUse] { return processorToUse.exportAirVoicing(); },
          "Air Tube Voicing", "airVoicingPanel", false)
{
    addAndMakeVisible (frontPanel);
    if (devTools)
        addDevTools();
    setResizable (true, true);
    resizableCorner->setLookAndFeel (&cornerLook);
    resizableCorner->addMouseListener (this, false);
    fitToPanel();
    startTimerHz (30);
}

juce::Point<int> PluginEditor::usableScreen() const
{
    const auto& displays = juce::Desktop::getInstance().getDisplays();
    const auto* display = isShowing() ? displays.getDisplayForRect (getScreenBounds()) : displays.getPrimaryDisplay();
    if (display == nullptr) return { 10000, 10000 };
    return { juce::roundToInt (display->userBounds.getWidth()), juce::roundToInt (display->userBounds.getHeight()) };
}

void PluginEditor::fitToPanel()
{
    const auto content = contentBounds();
    contentHeight = content.getHeight();
    screen = usableScreen();
    const juce::Point<int> full { content.getWidth(), content.getHeight() };
    const auto sized = [&content] (double s) { return juce::Point<double> (content.getWidth() * s, content.getHeight() * s).roundToInt(); };

    // Dragging the corner, or the host's own window, keeps the shape and stays on the screen.
    const auto least = sized (WindowSize::smallest), most = sized (WindowSize::fitting (WindowSize::largest, full, screen));
    auto& limits = *getConstrainer();
    limits.setSizeLimits (least.x, least.y, most.x, most.y);
    limits.setFixedAspectRatio (static_cast<double> (content.getWidth()) / content.getHeight());

    const juce::ScopedValueSetter<bool> guard (fitting, true);
    const auto size = sized (WindowSize::fitting (wantedScale, full, screen));
    if (size == juce::Point<int> (getWidth(), getHeight())) resized();
    else setSize (size.x, size.y);
}

void PluginEditor::childBoundsChanged (juce::Component* child)
{
    if (child == &frontPanel && getHeight() > 0 && contentBounds().getHeight() != contentHeight) fitToPanel();
}

void PluginEditor::setWindowScale (double wanted)
{
    wantedScale = WindowSize::bounded (wanted);
    fitToPanel();
}

void PluginEditor::mouseDoubleClick (const juce::MouseEvent& e)
{
    if (e.eventComponent == resizableCorner.get()) setWindowScale (WindowSize::normal);
}

void PluginEditor::rememberSize()
{
    if (juce::exactlyEqual (wantedScale, savedScale)) return;
    savedScale = wantedScale;
    sizeMemory.save (wantedScale);
}

void PluginEditor::CornerLook::drawCornerResizer (juce::Graphics& g, int width, int height, bool over, bool dragging)
{
    g.setColour (over || dragging ? PanelArt::ivory : PanelArt::dim);
    const auto right = static_cast<float> (width) - 3.0f, bottom = static_cast<float> (height) - 3.0f;
    for (const auto length : { 4.0f, 8.0f, 12.0f })
        g.drawLine (right - length, bottom, right, bottom - length, 1.2f);
}

void PluginEditor::addDevTools()
{
    parameterEditor.setResizable (false, false);
    parameterView.addAndMakeVisible (parameterEditor);
    addChildComponent (parameterView);
    addAndMakeVisible (allParameters);
    allParameters.setComponentID ("allParametersToggle");
    allParameters.onClick = [this]
    {
        const auto showAll = ! parameterView.isVisible();
        parameterView.setVisible (showAll);
        frontPanel.setVisible (! showAll);
        allParameters.setButtonText (showAll ? "Front panel" : "All parameters");
    };
    addChildComponent (workbenchBackdrop);
    addChildComponent (voicingPanel);
    addChildComponent (inputVoicingPanel);
    addChildComponent (tubeVoicingPanel);
    addChildComponent (gainTubeVoicingPanel);
    addChildComponent (detectorVoicingPanel);
    addChildComponent (unitVoicingPanel);
    addChildComponent (airVoicingPanel);
    addAndMakeVisible (voicingToggle);
    for (auto* button : { &inputStage, &outputStage, &tubeStage, &gainTubeStage, &detectorStage, &unitStage, &airStage })
        addChildComponent (button);
    inputStage.setComponentID ("voicingStageInput");
    outputStage.setComponentID ("voicingStageOutput");
    tubeStage.setComponentID ("voicingStageTube");
    gainTubeStage.setComponentID ("voicingStageGainTube");
    detectorStage.setComponentID ("voicingStageDetector");
    unitStage.setComponentID ("voicingStageUnit");
    airStage.setComponentID ("voicingStageAir");
    for (auto* button : { &inputStage, &outputStage, &tubeStage, &gainTubeStage, &detectorStage, &unitStage, &airStage })
    {
        button->setClickingTogglesState (false);
        button->setColour (juce::TextButton::buttonOnColourId, juce::Colour (0xff287f9b));
    }
    inputStage.onClick = [this] { showStage (Stage::input); };
    outputStage.onClick = [this] { showStage (Stage::output); };
    tubeStage.onClick = [this] { showStage (Stage::tube); };
    gainTubeStage.onClick = [this] { showStage (Stage::gainTube); };
    detectorStage.onClick = [this] { showStage (Stage::detector); };
    unitStage.onClick = [this] { showStage (Stage::unit); };
    airStage.onClick = [this] { showStage (Stage::air); };
    outputStage.setToggleState (true, juce::dontSendNotification);
    voicingToggle.setComponentID ("voicingToggle");
    voicingToggle.onClick = [this] { showWorkbench (! voicingVisible()); };
}

PluginEditor::~PluginEditor()
{
    stopTimer();
    rememberSize();
    resizableCorner = nullptr; // Before its look goes.
}

void PluginEditor::updateStageVisibility (bool show)
{
    voicingPanel.setVisible (show && shownStage == Stage::output);
    inputVoicingPanel.setVisible (show && shownStage == Stage::input);
    tubeVoicingPanel.setVisible (show && shownStage == Stage::tube);
    gainTubeVoicingPanel.setVisible (show && shownStage == Stage::gainTube);
    detectorVoicingPanel.setVisible (show && shownStage == Stage::detector);
    unitVoicingPanel.setVisible (show && shownStage == Stage::unit);
    airVoicingPanel.setVisible (show && shownStage == Stage::air);
}

void PluginEditor::showWorkbench (bool show)
{
    updateStageVisibility (show);
    for (auto* button : { &inputStage, &outputStage, &tubeStage, &gainTubeStage, &detectorStage, &unitStage, &airStage })
        button->setVisible (show);
    voicingToggle.setButtonText (show ? "Hide voicing" : "Show voicing");
    workbenchBackdrop.setVisible (show);
}

void PluginEditor::showStage (Stage stage)
{
    shownStage = stage;
    inputStage.setToggleState (stage == Stage::input, juce::dontSendNotification);
    outputStage.setToggleState (stage == Stage::output, juce::dontSendNotification);
    tubeStage.setToggleState (stage == Stage::tube, juce::dontSendNotification);
    gainTubeStage.setToggleState (stage == Stage::gainTube, juce::dontSendNotification);
    detectorStage.setToggleState (stage == Stage::detector, juce::dontSendNotification);
    unitStage.setToggleState (stage == Stage::unit, juce::dontSendNotification);
    airStage.setToggleState (stage == Stage::air, juce::dontSendNotification);
    showWorkbench (true);
}

void PluginEditor::paint (juce::Graphics& graphics)
{
    graphics.fillAll (juce::Colour (0xff141312));
}

void PluginEditor::resized()
{
    // Everything is laid out at 100 % and scaled as a whole. A host may give the window a
    // shape of its own; then it sits in the middle.
    const auto content = contentBounds();
    const auto across = static_cast<double> (getWidth()) / content.getWidth(), down = static_cast<double> (getHeight()) / content.getHeight();
    scale = std::abs (across * content.getHeight() - getHeight()) <= 1.0 ? across : std::min (across, down);
    if (! fitting && std::abs (scale - wantedScale) * content.getWidth() > 1.0) wantedScale = WindowSize::bounded (scale); // Dragged.
    const auto margin = [this] (int available, int full) { return static_cast<float> (std::max (0, static_cast<int> ((available - full * scale) * 0.5 + 0.01))); };
    const auto transform = juce::AffineTransform::scale (static_cast<float> (scale)).translated (margin (getWidth(), content.getWidth()), margin (getHeight(), content.getHeight()));
    for (auto* child : getChildren())
        if (child != resizableCorner.get()) child->setTransform (transform);

    frontPanel.setTopLeftPosition (0, 0);
    if (! devTools)
        return;

    parameterView.setBounds (frontPanel.getBounds());
    parameterEditor.setBounds (parameterView.getLocalBounds());

    auto bar = contentBounds().removeFromBottom (devBarHeight).reduced (8, 6);
    allParameters.setComponentID ("allParametersToggle");
    allParameters.setBounds (bar.removeFromLeft (140));
    bar.removeFromLeft (8);
    voicingToggle.setBounds (bar.removeFromLeft (120));
    bar.removeFromLeft (16);
    // Signal-path parts in order, then the control side and the unit.
    for (auto* button : { &inputStage, &gainTubeStage, &airStage, &tubeStage, &outputStage, &detectorStage, &unitStage })
    {
        button->setBounds (bar.removeFromLeft (104));
        bar.removeFromLeft (4);
    }

    const auto workbench = frontPanel.getBounds().removeFromRight (workbenchWidth);
    workbenchBackdrop.setBounds (workbench);
    for (auto* panel : std::initializer_list<juce::Component*> { &voicingPanel, &inputVoicingPanel, &tubeVoicingPanel, &gainTubeVoicingPanel,
             &detectorVoicingPanel, &unitVoicingPanel, &airVoicingPanel })
        panel->setBounds (workbench.reduced (10));
}

void PluginEditor::timerCallback()
{
    if (! juce::ModifierKeys::getCurrentModifiers().isAnyMouseButtonDown())
    {
        rememberSize(); // Once the drag is over.
        // The window opens before it is known where, and may move to another screen later.
        if (isShowing() && usableScreen() != screen) fitToPanel();
    }
    if (devTools && voicingVisible())
    {
        voicingPanel.refresh();
        inputVoicingPanel.refresh();
        tubeVoicingPanel.refresh();
        gainTubeVoicingPanel.refresh();
        detectorVoicingPanel.refresh();
        unitVoicingPanel.refresh();
        airVoicingPanel.refresh();
    }
}
