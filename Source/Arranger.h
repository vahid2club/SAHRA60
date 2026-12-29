// Arranger: FX pads, intro, variations, fills, ending, transport; SHIFT and MAP are placed by the editor
struct SceneButton : TextButton
{
    std::function<void()> onMenu;
    void mouseDown(const MouseEvent& e) override { if (e.mods.isPopupMenu()) { if (onMenu) onMenu(); } else TextButton::mouseDown(e); }
    void mouseUp(const MouseEvent& e) override { if (!e.mods.isPopupMenu()) TextButton::mouseUp(e); }
};
struct Arranger : Component, Timer
{
    Arp& a;
    TextButton shift { "SHIFT" }, start { "START" }, stop { "STOP" }, map { "MAP" }, pad[4], lead[LEADS],
               sampleBtn { "SAMPLES" }, rackBtn { "DRUM RACK" };
    SceneButton sc[Arp::SCENES];
    bool mapping = false;
    void sceneMenu(int i)
    {
        PopupMenu menu;
        menu.addItem(1, "Copy");
        menu.addItem(2, "Paste (replace all)", a.clip != nullptr);
        if (i == Arp::S_INTRO || i >= Arp::S_FILL1)
        {
            menu.addSeparator();
            menu.addItem(10, "Length: Auto", true, a.sceneBars[i].load() == 0);
            for (int n : { 1, 2, 3 }) menu.addItem(30 + n, "Length: " + String(n) + " beat", true, a.sceneBars[i].load() == -n);
            for (int n : { 1, 2, 4, 8 }) menu.addItem(10 + n, "Length: " + String(n) + " bar", true, a.sceneBars[i].load() == n);
        }
        menu.showMenuAsync(PopupMenu::Options().withTargetComponent(sc[i]), [safe = Component::SafePointer<Arranger>(this), i](int r)
        {
            if (safe == nullptr || r == 0) return;
            auto& arp = safe->a;
            if (r == 1) arp.copyScene(i);
            else if (r == 2) { arp.pasteScene(i); if (safe->onChange) safe->onChange(); }
            else arp.sceneBars[i] = r > 30 ? 30 - r : r - 10;
        });
    }
    std::function<void()> onChange, onSamples, onPresets, onRack;
    int shown = -1, ticks = 0;
    Arranger(Arp& p) : a(p)
    {
        for (auto* b : { &start, &stop, &sampleBtn, &rackBtn }) addAndMakeVisible(b);
        for (int i = 0; i < Arp::SCENES; ++i) { addAndMakeVisible(sc[i]); sc[i].onClick = [this, i] { click(i); }; sc[i].onMenu = [this, i] { sceneMenu(i); }; }
        for (int i = 0; i < 4; ++i)
        {
            addAndMakeVisible(pad[i]);
            pad[i].onClick = [this, i]
            {
                if (!mapping && a.samples.slot[SampleBank::FIRST_PAD + i].path.isEmpty()) { if (onSamples) onSamples(); }
                else click(Arp::T_PAD + i);
            };
        }
        for (int i = 0; i < LEADS; ++i) lead[i].onClick = [this, i] { click(Arp::T_LEAD + i); };
        shift.onClick = [this] { click(Arp::T_SHIFT); };
        start.onClick = [this] { click(Arp::T_START); };
        stop.onClick = [this] { click(Arp::T_STOP); };
        map.onClick = [this] { mapping = !mapping; a.mapMode = mapping; a.learn = -1; a.mixLearn = -1; timerCallback(); };
        rackBtn.onClick = [this] { if (onRack) onRack(); };
        sampleBtn.onClick = [this] { if (onSamples) onSamples(); };
        startTimerHz(15); timerCallback();
    }
    void click(int target)
    {
        if (!mapping) a.perform(target);
        else if (a.learn.load() == target)   // second click: remove the mapping
        { a.midiMap[target] = -1; a.keyMap[target] = 0; a.learn = -1; a.mapDirty = true; }
        else
        {
            a.learn = target;
            if (auto* editor = shift.getParentComponent()) editor->grabKeyboardFocus();
        }
        timerCallback();
    }
    Button& button(int t)
    {
        if (t < Arp::SCENES) return sc[t];
        if (t >= Arp::T_LEAD) return lead[t - Arp::T_LEAD];
        if (t >= Arp::T_PAD) return pad[t - Arp::T_PAD];
        return t == Arp::T_SHIFT ? shift : t == Arp::T_START ? start : stop;
    }
    String mapped(int target) const
    {
        String text;
        const int m = a.midiMap[target].load(), k = a.keyMap[target].load();
        if (m >= 128) text = "CC" + String(m - 128);
        else if (m >= 0) text = MidiMessage::getMidiNoteName(m, true, true, 3);
        if (k != 0) text << (text.isEmpty() ? "" : " / ") << KeyPress(k).getTextDescription().toUpperCase();
        return text;
    }
    void timerCallback() override
    {
        if (++ticks % 8 == 0) a.refreshUsed();
        map.setToggleState(mapping, dontSendNotification);
        const char* names[] = { "INTRO", "VAR 1", "VAR 2", "VAR 3", "VAR 4", "FILL 1", "FILL 2", "FILL 3", "FILL 4", "ENDING",
                                "SHIFT", "START", "STOP", "PAD 1", "PAD 2", "PAD 3", "PAD 4", "1", "2", "3", "4", "5" };
        for (int i = 0; i < Arp::TARGETS; ++i)
        {
            String t = names[i];
            if (i >= Arp::T_LEAD)
            {
                const int slot = i - Arp::T_LEAD;
                auto* inst = a.host[Arp::leadHost(slot)].inst.get();
                if (!mapping) t << "   " << (inst != nullptr ? inst->getName() : String(leadSoundName[a.leadSound[slot].load()]));
                button(i).setToggleState(a.leadSlot.load() == slot, dontSendNotification);
            }
            if (mapping) t << (a.learn.load() == i ? String(" ...") : mapped(i).isEmpty() ? String() : "=" + mapped(i));
            button(i).setButtonText(t);
        }
        if (!mapping) start.setButtonText(a.run.load() ? "STOP" : "START");
        stop.setVisible(mapping);
        shift.setToggleState(a.shift.load(), dontSendNotification);
        start.setToggleState(a.run.load(), dontSendNotification);
        for (int i = 0; i < 4; ++i) pad[i].setToggleState(a.samples.slot[SampleBank::FIRST_PAD + i].playing.load(), dontSendNotification);
        const int now = a.scene.load(), next = a.queued.load();
        for (int i = 0; i < Arp::SCENES; ++i)   // lit = current, blinking = waiting for the bar line
            sc[i].setToggleState(i == now || (i == next && ticks % 4 < 2), dontSendNotification);
        if (now != shown) { shown = now; if (onChange) onChange(); }
        repaint();
    }
    Rectangle<int> panels[4];
    void resized() override
    {
        const float k = jmin(1.0f, getWidth() / 764.0f);
        auto px = [k](int v) { return roundToInt(v * k); };
        const int top = 18, h = (getHeight() - top - 6) / 3;
        int x = jmax(0, (getWidth() - px(764)) / 2);
        auto group = [&](int index, int width) { panels[index] = { x, 0, px(width), getHeight() }; const int inner = x + px(8); x += px(width + 12); return inner; };
        auto place = [&](Component& c, int left, int row, int rows, int width) { c.setBounds(left, top + row * h + 3, px(width), rows * h - 6); };
        const int t = group(0, 108);
        place(start, t, 0, 2, 92); place(stop, t, 2, 1, 92);
        const int s = group(1, 500);
        place(sc[Arp::S_INTRO], s, 0, 2, 76); place(sc[Arp::S_END], s + px(408), 0, 2, 76);
        for (int i = 0; i < 4; ++i)
        {
            const int cx = s + px(84 + i * 80);
            place(sc[Arp::S_VAR1 + i], cx, 0, 1, 76); place(sc[Arp::S_FILL1 + i], cx, 1, 1, 76); place(pad[i], cx, 2, 1, 76);
        }
        const int l = group(2, 120);
        const int half = (getHeight() - top - 6) / 2;
        sampleBtn.setBounds(l, top + 3, px(104), half - 6); rackBtn.setBounds(l, top + half + 3, px(104), half - 6);
    }
    void paint(Graphics& g) override
    {
        const char* titles[] = { "PLAY", "SONG SECTIONS  /  PADS", "LIBRARY" };
        g.setFont(Font(11.0f, Font::bold));
        for (int i = 0; i < 3; ++i)
        {
            g.setColour(Colours::white.withAlpha(0.05f)); g.fillRoundedRectangle(panels[i].toFloat(), 8.0f);
            g.setColour(Colours::white.withAlpha(0.45f)); g.drawText(titles[i], panels[i].withHeight(18), Justification::centred);
        }
    }
    void paintOverChildren(Graphics& g) override   // dot = this scene has notes
    {
        g.setColour(noteCol);
        for (int i = 0; i < Arp::SCENES && !mapping; ++i)
            if (a.sceneUsed[i].load()) g.fillEllipse((float) sc[i].getX() + 8, (float) sc[i].getBounds().getCentreY() - 2.5f, 5.0f, 5.0f);
    }
};
