// Included inside the application translation unit so the test uses its real display path.
bool CapturePlaytest(const std::filesystem::path& file, bool offscreen)
{
    scene->Draw();
    const DWORD bytes = ((windowWidth * 3 + 3) & ~3) * windowHeight;
    std::vector<unsigned char> pixels(bytes);
    glReadBuffer(offscreen ? GL_COLOR_ATTACHMENT0 : GL_BACK);
    glPixelStorei(GL_PACK_ALIGNMENT, 4);
    glReadPixels(0, 0, windowWidth, windowHeight, GL_BGR, GL_UNSIGNED_BYTE, pixels.data());
    BITMAPINFOHEADER info{};
    info.biSize = sizeof(info);
    info.biWidth = windowWidth;
    info.biHeight = windowHeight;
    info.biPlanes = 1;
    info.biBitCount = 24;
    BITMAPFILEHEADER header{};
    header.bfType = 0x4d42;
    header.bfOffBits = sizeof(header) + sizeof(info);
    header.bfSize = header.bfOffBits + bytes;
    std::ofstream out(file, std::ios::binary);
    out.write(reinterpret_cast<const char*>(&header), sizeof(header));
    out.write(reinterpret_cast<const char*>(&info), sizeof(info));
    out.write(reinterpret_cast<const char*>(pixels.data()), bytes);
    return out.good() && glGetError() == GL_NO_ERROR;
}

bool HiddenPlaytest(const std::filesystem::path& output, bool paced)
{

    if (!game.chapter.enabled)
        game.StartLetterChapter();
    bool offscreen = false;
    const auto tap = [](unsigned char key)
    {
        KeyDown(key);
        game.Release(key);
    };
    const auto shot = [&](const std::string& label)
    {
        return CapturePlaytest(output / (label + "-" + std::to_string(windowWidth) + "x" + std::to_string(windowHeight) + ".bmp"), offscreen);
    };
    std::ofstream costs(output / "logging-cost.csv");
    costs << "phase,mean_frame_ms,mean_log_ms,p99_log_ms,max_log_ms\n";
    std::ofstream budget(output / "budget-120.csv");
    budget << "phase,fps,p99_ms,over_budget_frames,sample_frames\n";
    std::ofstream phases(output / "phases.csv");
    phases << "phase,first,last\n";
    for (const std::string name : {"intro", "village", "road", "sentinel", "gemini"})
    {
        if (name == "village") game.Press(13);
        if (name == "road" || name == "sentinel")
        {
            game.chapter.stage = LetterChapter::Stage::Road;
            game.chapter.route = LetterChapter::Route::Night;
            game.chapter.rune = LetterChapter::Rune::Return;
            game.player.pos = name == "road" ? LetterChapter::Relays[1] : LetterChapter::Sentinel + Vec{0,160};
            game.camera = game.player.pos;
            game.Nearby();
        }
        if (name == "gemini")
        {
            game.bossAwake = false;
            game.levelOneComplete = true;
            game.chapter.stage = LetterChapter::Stage::Twins;
            game.chapter.address = 55;
            game.player.pos = game.camera = BossSpawn + Vec{0,150};
            game.player.hp = game.player.maxHp;
            game.Nearby();
        }
        scene->Sync();
        std::vector<double> logCosts, frameTimes;
        double totalFrameMs = 0;
        auto deadline = FrameClock::now();
        for (int i = 0; i < 390; ++i)
        {
            if (i == 30) phases << name << ',' << frameNumber + 1 << ',';
            const auto start = std::chrono::steady_clock::now();
            scene->Update(1.f / 60);
            GameAudio::Update(game, true);
            if (!GameAudio::MixTestStep()) return false;
            const auto mid = std::chrono::steady_clock::now();
            monitoring.Publish(game, renderer->Stats(), frameNumber, lastFrameMs, lastDrawMs, 0, false);
            lastUpdateMs = std::chrono::duration<double,std::milli>(mid-start).count();
            lastMonitorMs = std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-mid).count();
            lastSteps = 1;
            Display();
            if (i >= 30) { frameTimes.push_back(lastFrameMs); logCosts.push_back(previousLogMs); totalFrameMs += lastFrameMs; }
            if (paced)
            {
                deadline = NextFrame(deadline, start, true);
                do { WaitForFrame(deadline); } while (FrameClock::now() < deadline);
            }
        }
        std::sort(frameTimes.begin(), frameTimes.end());
        const auto overBudget = frameTimes.end() - std::upper_bound(frameTimes.begin(), frameTimes.end(), 1000.0 / 120);
        budget << name << ',' << 1000.0 * frameTimes.size() / totalFrameMs << ','
               << frameTimes[frameTimes.size() * 99 / 100] << ',' << overBudget << ',' << frameTimes.size() << '\n';
        double totalLogMs = 0;
        for (double ms : logCosts) totalLogMs += ms;
        std::sort(logCosts.begin(), logCosts.end());
        costs << name << ',' << totalFrameMs / logCosts.size() << ',' << totalLogMs / logCosts.size() << ','
              << logCosts[logCosts.size()*99/100] << ',' << logCosts.back() << '\n';
        phases << frameNumber << '\n';
        if (!shot(name)) return false;
    }
    if (game.panel == Panel::None)
    {
        // Low-health rim and damage shake are presentation only; capture both for review.
        game.player.hp = game.player.maxHp / 6;
        scene->Update(1.f / 60);
        if (!shot("low-health")) return false;
    }
    const auto resetMode = [&](bool chapter)
    {
        game = Game(game.seed);
        if (chapter) game.StartLetterChapter();
        game.savePath = output / (chapter ? "chapter-ui-slot.txt" : "sandbox-slot.txt");
        tap(13);
        game.player.pos = game.camera = LetterChapter::Sender;
        game.Nearby();
        scene->Sync();
    };
    resetMode(true);
    // Request an exact pixel surface even on desktops smaller than the requested output.
    // The hidden GLFW context and its real backbuffer are never resized or activated.
    struct CaptureTarget
    {
        GLuint fbo = 0, color = 0, depth = 0;
        int originalW = windowWidth, originalH = windowHeight;
        ~CaptureTarget()
        {
            renderer->SetOutputFramebuffer(0);
            glBindFramebuffer(GL_FRAMEBUFFER, 0);
            glDeleteFramebuffers(1, &fbo);
            glDeleteRenderbuffers(1, &color);
            glDeleteRenderbuffers(1, &depth);
            Resize(window, originalW, originalH);
        }
        bool Allocate(int w, int h)
        {
            Resize(window, w, h);
            glBindFramebuffer(GL_FRAMEBUFFER, fbo);
            glBindRenderbuffer(GL_RENDERBUFFER, color);
            glRenderbufferStorage(GL_RENDERBUFFER, GL_RGBA8, w, h);
            glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_RENDERBUFFER, color);
            glBindRenderbuffer(GL_RENDERBUFFER, depth);
            glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH_COMPONENT24, w, h);
            glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, depth);
            glDrawBuffer(GL_COLOR_ATTACHMENT0);
            return glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE;
        }
    } target;
    glGenFramebuffers(1, &target.fbo);
    glGenRenderbuffers(1, &target.color);
    glGenRenderbuffers(1, &target.depth);
    renderer->SetOutputFramebuffer(target.fbo);
    offscreen = true;
    for (const auto size : {std::pair{640,360}, {1280,720}, {1920,1080}, {1024,768}})
    {
        if (!target.Allocate(size.first, size.second)) return false;
        game.panel = Panel::None;
        game.showSociety = false;
        scene->Sync();
        if (!shot("hud")) return false;
        tap('n');
        if (!game.showSociety || !shot("residents")) return false;
        tap('n');
        tap(27);
        scene->Sync();
        if (game.panel != Panel::Pause || !shot("pause")) return false;
        tap(27);
    }
    if (!target.Allocate(640, 360)) return false;
    tap('e');
    tap('1');
    scene->Sync();
    if (game.chapter.stage != LetterChapter::Stage::Route || !shot("route-comparison")) return false;
    for (const auto& stop : {std::pair{LetterChapter::Shop, "route-shop"},
             std::pair{LetterChapter::Night, "route-night"}})
    {
        game.player.pos = game.camera = stop.first;
        game.Nearby();
        tap('e');
        scene->Sync();
        if (game.panel == Panel::None || !shot(stop.second)) return false;
        tap(27);
    }
    tap(27);
    game.RequestSave();
    scene->Sync();
    if (game.panel != Panel::Pause || !std::filesystem::exists(game.savePath) || !shot("pause-saved")) return false;
    resetMode(false);
    if (!target.Allocate(1280, 720)) return false;
    game.farmKills = 6;
    game.learnedDrops = 15;
    game.AddExperience(65);
    scene->Update(1.f / 60);
    if (!game.bossAwake || game.InTown(game.boss.pos)) return false;
    game.player.pos = game.camera = game.boss.pos - Vec{100, 0};
    game.Nearby();
    game.autoFire = false;
    game.boss.cooldown = 0;
    scene->Update(1.f / 60);
    if (game.boss.windup <= 0 || !shot("sandbox-wave")) return false;
    const int hp = game.player.hp;
    for (int tick = 0; tick < 68; ++tick) scene->Update(1.f / 60);
    if (game.player.hp >= hp) return false;
    tap(27);
    game.RequestSave();
    const int savedHp = game.player.hp;
    game.player.hp = 1;
    game.RequestLoad();
    tap(13);
    scene->Sync();
    if (game.chapter.enabled || game.player.hp != savedHp || !game.bossAwake || Length(game.boss.pos - BossSpawn) > .01f ||
        !std::filesystem::exists(game.savePath) || !shot("sandbox-restored")) return false;
    // An existing slot is a regular file, so creating a monitor directory inside it must fail.
    Monitoring failedSink;
    failedSink.Open(game.savePath, L"failure-test");
    if (failedSink.Publish(game, renderer->Stats(), frameNumber, lastFrameMs, lastDrawMs, 0, false))
        return false;
    const float before = game.clock;
    scene->Update(1.f / 60);
    return game.clock > before && phases.good() && costs.good() && budget.good();
}
