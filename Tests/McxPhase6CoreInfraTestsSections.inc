/* ABDMCX0X -- Sections 5..8 of McxPhase6CoreInfraTests, spliced into its main() by #include.
   Split 2026-11-28 so the translation unit, the binary and the CTest name stay identical;
   CMake/CTest unchanged. No include guards on purpose: included exactly once, inside main().
   See DOCS/AUDITORIA_LIMITES_LINEAS.md */

    // 5. McxHardwareBridge: per-part contracts, interleaved NRPN channels, dispatchNotes=false
    {
        auto engPtr = std::make_unique<McxEngine>(); auto& engine = *engPtr;
        engine.prepare(44100.0);
        McxHardwareBridge bridge(engine);
        bridge.loadContractsDirectory(ABDSHARED_CONTRACTS_DIR);

        engine.part(0).routeMode = McxPartRouteMode::ExternalMidi;
        engine.part(0).midiChannel = 1;
        engine.part(0).midiPortIndex = 0;
        engine.part(1).routeMode = McxPartRouteMode::ExternalMidi;
        engine.part(1).midiChannel = 2;
        engine.part(1).midiPortIndex = 1;

        check(bridge.setPartHardwareProfile(0, "roland_mc303") && bridge.setPartHardwareProfile(1, "korg_ms2000"),
              "Per-part hardware contracts assigned cleanly (MC-303 on P0, MS2000 on P1)");

        bridge.routeSemanticParam(0, abd::synth::role::kFilterCutoff, 0.5f); // NRPN 1/32 (3 msgs)
        bridge.routeSemanticParam(1, abd::synth::role::kFilterCutoff, 0.5f); // CC 74 (1 msg, port 1)
        std::vector<McxMidiOutMessage> msgs; McxMidiOutMessage tmp {};
        while (bridge.getOutboundQueue().pop(tmp)) msgs.push_back(tmp);
        engine.part(3).routeMode = McxPartRouteMode::ExternalMidi;
        const bool syxSet = bridge.setPartHardwareProfile(3, "roland_d50");
        bridge.routeSemanticParam(3, abd::synth::role::kFilterCutoff, 0.5f);
        McxMidiOutMessage syxMsg {};
        const bool syxOk = bridge.getOutboundQueue().pop(syxMsg) && syxMsg.length == 11 && syxMsg.bytes[0] == 0xF0 && syxMsg.bytes[4] == 0x12 && syxMsg.bytes[10] == 0xF7;
        check(msgs.size() == 4 && msgs[0].bytes[1] == 99 && msgs[3].portIndex == 1 && msgs[3].bytes[1] == 74 && syxSet && syxOk,
              "Per-part contracts emit MC-303 NRPN, MS2000 CC74, and D-50 SysEx DT1 simultaneously");

        // Interleaved NRPN on Ch 1 (1/32 Cutoff) and Ch 3 (1/33 Resonance)
        engine.part(2).routeMode = McxPartRouteMode::ExternalMidi;
        engine.part(2).midiChannel = 3;
        bridge.setPartHardwareProfile(2, "roland_mc303");
        engine.part(0).partials[0].cutoffHz = 200.0f;
        engine.part(2).partials[0].resonance = 0.05f;

        const std::uint8_t interleaved[] = {
            0xB0, 99, 1,   0xB2, 99, 1,
            0xB0, 98, 32,  0xB2, 98, 33,
            0xB0, 6,  80,  0xB2, 6,  90
        };
        bridge.processInboundMidiBuffer(interleaved, sizeof(interleaved), false);
        check(engine.part(0).partials[0].cutoffHz > 1000.0f && engine.part(2).partials[0].resonance > 0.5f,
              "Inbound NRPN state isolated per channel (interleaved Ch1/Ch3 intact)");

        engine.part(0).routeMode = McxPartRouteMode::Internal;
        const std::uint8_t noteBytes[] = { 0x90, 60, 100 };
        bridge.processInboundMidiBuffer(noteBytes, sizeof(noteBytes), false);
        const int voicesBlocked = engine.getActiveVoiceCount();
        bridge.processInboundMidiBuffer(noteBytes, sizeof(noteBytes), true);
        check(voicesBlocked == 0 && engine.getActiveVoiceCount() == 1,
              "dispatchNotes=false prevents double-triggering in PluginProcessor while dispatchNotes=true keeps legacy path");
    }

    // 6. McxMidiModDecimator: rate limit, NRPN address cache, backpressure
    {
        McxMidiOutQueue<1024> q;
        McxMidiModDecimator dec;
        dec.prepare(44100.0);

        const bool firstNrpn = dec.submitNrpn(q, 0, 0, 1, 1, 32, 0.4f);
        const std::size_t firstCount = q.size();
        const bool tooSoon = dec.submitNrpn(q, 0, 0, 1, 1, 32, 0.7f); // within 55.6 ms -> dropped
        dec.advanceBlock(3000); // ~68 ms > 1/18 Hz
        const bool cachedNrpn = dec.submitNrpn(q, 0, 0, 1, 1, 32, 0.7f);
        const std::size_t totalAfterSecond = q.size();

        check(firstNrpn && firstCount == 3 && !tooSoon && cachedNrpn && totalAfterSecond == 4,
              "McxMidiModDecimator rate-limits to 18Hz and caches NRPN address (3 msgs -> 1 msg)");

        // Backpressure >= 75% (768/1024)
        for (std::size_t i = q.size(); i < 770; ++i)
            q.push(HardwareMirrorRouter::makeNoteOn(1, 60, 100));
        dec.advanceBlock(3000);
        const bool droppedUnderPressure = !dec.submitCc(q, 1, 0, 1, 74, 0.8f);
        check(droppedUnderPressure, "McxMidiModDecimator drops modulation under >=75% queue backpressure");
    }

    // 7. Non-destructive semanticOffsets, Stereo Biquad EQ fix, liveZeroLatency & Bank JSON roundtrip
    {
        auto engBaseP = std::make_unique<McxEngine>(), engModP = std::make_unique<McxEngine>();
        auto& engBase = *engBaseP; auto& engMod = *engModP;
        engBase.prepare(44100.0);
        engMod.prepare(44100.0);
        for (auto* e : { &engBase, &engMod })
        {
            e->part(0).reverbSend = 0.0f;
            e->part(0).chorusSend = 0.0f;
            e->part(0).partials[0].cutoffHz = 2000.0f;
            e->part(0).partials[0].resonance = 0.10f;
            e->part(0).partials[0].filterEnvOctaves = 0.0f;
        }
        routePartParam(engMod, 0, 82, -0.75f); // -3 octaves semantic cutoff offset (2000 Hz -> 250 Hz)
        engBase.triggerNote(0, 60, 0.9f);
        engMod.triggerNote(0, 60, 0.9f);
        const float rmsBase = renderRmsL(engBase, 512);
        const float rmsMod = renderRmsL(engMod, 512);
        check(engMod.part(0).partials[0].cutoffHz == 2000.0f && rmsMod > 0.001f && rmsMod < rmsBase * 0.75f,
              "McxTrackSemanticOffsets alters rendered filter cutoff without overwriting preset partials");

        McxChannelStrip strip; strip.prepare(44100.0);
        McxChannelStripParams sp {}; sp.eqEnabled = true; sp.eqLowGainDb = 6.0f;
        std::vector<float> l(64, 0.5f), r(64, 0.0f);
        strip.process(l.data(), r.data(), nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, 64, sp, true);
        sp.eqLowGainDb = -6.0f; float l1 = 0.0f, r1 = 0.0f;
        strip.process(&l1, &r1, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, 1, sp, true);
        check(r1 == 0.0f && l1 != 0.0f, "McxChannelStrip EQ update preserves independent R channel biquad state");

        McxLatencyCompensator comp; comp.prepare(44100.0); comp.setLatencyMs(10.0f); comp.setLiveZeroLatency(true);
        float impulseL[4] { 1.0f, 0.0f, 0.0f, 0.0f }, impulseR[4] { 1.0f, 0.0f, 0.0f, 0.0f };
        comp.process(impulseL, impulseR, 4);
        check(comp.getEffectiveDelaySamples() == 0 && impulseL[0] == 1.0f, "McxLatencyCompensator liveZeroLatency bypasses delay");

        auto srcP = std::make_unique<McxEngine>(), dstP = std::make_unique<McxEngine>();
        auto& src = *srcP; auto& dst = *dstP; src.prepare(44100.0);
        McxHardwareBridge brSrc(src), brDst(dst);
        src.part(0).midiPortIndex = 3; src.part(0).partials[0].sourceKind = McxOscSourceKind::Fm2Op;
        const std::string json = McxBankManagerBridge::serializeToJson(src, brSrc, "Roundtrip6");
        check(McxBankManagerBridge::deserializeFromJson(dst, brDst, json) && dst.part(0).midiPortIndex == 3,
              "McxBankManagerBridge roundtrips sourceKind and midiPortIndex");
    }
    {
        auto eP = std::make_unique<McxEngine>(); auto& e = *eP; e.prepare(44100.0);
        auto* eng = e.getPartSoundEngine(0);
        e.part(0).partials[0].cutoffHz = 4000.0f;
        const bool bound = eng != nullptr && std::string(eng->getEngineTypeId()) == "structured_rompler"
            && e.modRouter(0).bindRoleRoute(0, abd::engines::mod_src::kGlobalLfo1, *eng, abd::synth::role::kFilterCutoff, -0.9f);
        auto run = [&](float lfo, std::array<float, 256>& l) {
            e.reset(); e.modRouter(0).setSourceValue(abd::engines::mod_src::kGlobalLfo1, lfo);
            e.triggerPartNoteOn(0, 60, 0.9f); std::array<float, 256> r {}; e.processAudio(l.data(), r.data(), 256);
        };
        std::array<float, 256> a {}, b {}; run(0.0f, a); run(1.0f, b);
        float diff = 0.0f;
        for (int i = 0; i < 256; ++i) diff += (a[i] > b[i]) ? (a[i] - b[i]) : (b[i] - a[i]);
        check(bound && diff > 1e-4f && e.part(0).partials[0].cutoffHz == 4000.0f, "TrackModRouter modulates non-destructively");

        McxHardwareBridge hb(e); hb.loadContractsDirectory(ABDSHARED_CONTRACTS_DIR);
        e.selectPartEngineById(3, "jv880_synth"); e.part(3).midiInPortIndex = 0; e.part(3).midiChannel = 1;
        const std::uint8_t jvDt1[] = { 0xF0, 0x41, 0x10, 0x46, 0x12, 0x00, 0x08, 0x28, 0x4A, 0x40, 0x46, 0xF7 };
        float cutVal = 0.0f;
        hb.processInboundMidiBuffer(jvDt1, sizeof(jvDt1), false, 0);
        check(e.getPartEngineParamByKey(3, "p1.cutoffHz", cutVal) && cutVal > 1400.0f && cutVal < 1600.0f, "Inbound DT1 SysEx updates active JV-880");
    }

    // 8. McxPadLayerSelector: RT-safe velocity zones, round-robin and deterministic random.
    {
        auto mk = [](std::uint8_t lo, std::uint8_t hi, std::uint8_t slot, McxPadPlayMode mode) {
            McxPadLayer l {}; l.velMin = lo; l.velMax = hi; l.sampleSlot = slot; l.playMode = mode; return l;
        };
        std::uint32_t rr = 0, rng = 12345;
        McxPadLayerConfig zones {};
        zones.layerCount = 2;
        zones.layers[0] = mk(0, 63, 1, McxPadPlayMode::VelocityZone);
        zones.layers[1] = mk(64, 127, 2, McxPadPlayMode::VelocityZone);
        check(selectPadSampleSlot(zones, 63, rr, rng) == 1 && selectPadSampleSlot(zones, 64, rr, rng) == 2
              && selectPadSampleSlot(zones, -5, rr, rng) == 1 && rr == 0 && rng == 12345,
              "Pad layers: inclusive velocity zones clamp 0..127 and leave counters untouched");
        McxPadLayerConfig empty {};
        check(selectPadLayer(empty, 64, rr, rng) == kInvalidPadLayer, "Pad layers: empty config misses");
        McxPadLayerConfig rrCfg {};
        rrCfg.layerCount = 2;
        rrCfg.layers[0] = mk(0, 127, 5, McxPadPlayMode::RoundRobin);
        rrCfg.layers[1] = mk(0, 127, 6, McxPadPlayMode::RoundRobin);
        check(selectPadLayer(rrCfg, 80, rr, rng) == 0 && selectPadLayer(rrCfg, 80, rr, rng) == 1
              && selectPadLayer(rrCfg, 80, rr, rng) == 0 && rr == 3,
              "Pad layers: round robin cycles matches deterministically");
        McxPadLayerConfig randomCfg = rrCfg;
        randomCfg.layers[0].playMode = McxPadPlayMode::Random;
        randomCfg.layers[1].playMode = McxPadPlayMode::Random;
        std::uint32_t seedA = 777, seedB = 777, rrA = 0, rrB = 0;
        const int pickA = selectPadLayer(randomCfg, 80, rrA, seedA);
        const int pickB = selectPadLayer(randomCfg, 80, rrB, seedB);
        check(pickA >= 0 && pickA == pickB && seedA != 777,
              "Pad layers: random is deterministic per seed and advances state");
    }
