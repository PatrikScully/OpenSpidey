using Godot;
using OpenSpidey.Core.Frontend;
using OpenSpidey.Core.Saves;

namespace OpenSpidey.Game.Frontend;

public partial class ShellSession
{
    /// <summary>Shell_Options 0x4970B0 nested with file system / sound / display leaves.</summary>
    private async Task OptionsLoopAsync()
    {
        int next = ShellResult.Options;
        while (next != ShellResult.Back)
        {
            if (next == ShellResult.Options)
            {
                next = await NestedMenuLoopAsync("options", OriginalShellRules.OptionsMenu(controllerButtons: false, canvas.TextWidth),
                    OriginalShellRules.OptionsResult, allowSmokeBack: true);
                continue;
            }
            next = next switch
            {
                ShellResult.KeyboardConfig => await MessageScreenAsync("keyboard configuration",
                    "Keyboard bindings use the registered player actions.", "WASD move, Space jump, R swing, E zip, J/K/L combat."),
                ShellResult.JoystickConfig => await MessageScreenAsync("joystick configuration",
                    "No controller buttons are attached in this build.", "Connect a pad to remap face buttons."),
                ShellResult.Sound => await SoundLoopAsync(),
                ShellResult.Display => await MessageScreenAsync("display options",
                    "The shell keeps the original 512x240 design frame.", "Window size follows the Godot viewport."),
                ShellResult.FileSystem => await FileSystemLoopAsync(),
                ShellResult.ScreenAdjust => await MessageScreenAsync("screen adjust",
                    "Screen offsets are stored on gSaveGame.", "Use the host window to position the view."),
                _ => ShellResult.Options
            };
            if (next == ShellResult.Back) next = ShellResult.Options;
        }
    }

    private async Task<int> FileSystemLoopAsync()
    {
        FrontendState.CardLoad();
        int next = ShellResult.FileSystem;
        while (next != ShellResult.Back)
        {
            if (next == ShellResult.FileSystem)
            {
                next = await NestedMenuLoopAsync("file system", OriginalShellRules.FileSystemMenu(canvas.TextWidth),
                    OriginalShellRules.FileSystemResult, allowSmokeBack: true);
                continue;
            }
            if (next == ShellResult.LoadGame)
            {
                await LoadGameLoopAsync();
                next = ShellResult.FileSystem;
                continue;
            }
            if (next == ShellResult.SaveGame)
            {
                await SaveGameLoopAsync();
                next = ShellResult.FileSystem;
                continue;
            }
            next = ShellResult.FileSystem;
        }
        return ShellResult.Options;
    }

    private async Task LoadGameLoopAsync()
    {
        OriginalMenu menu = new(256, 0, 0, 256, 256, 16) { MeasureText = canvas.TextWidth };
        OriginalShellRules.AddGameSlots(menu, FrontendState.Card,
            FrontendState.Resources.Data.Text[OriginalFrontendData.ReadErrorText],
            FrontendState.Resources.Data.Text[OriginalFrontendData.EmptySlotText]);
        menu.CentreY();
        menu.Zoom(0);
        int repeat = 0;
        while (true)
        {
            DrawZoomMenu(menu, "load game data", "Select a slot to load.");
            if (smoke?.ShouldAutoBack() == true) { Pad.Inject(ShellTriggers.Back); }
            Pad.Poll();
            if (menu.Update(mask => Pad.Check(mask, false), ref repeat)) audio?.Play(OriginalShellRules.AcceptSound);
            if (Pad.Check(ShellTriggers.Back, true, true)) { audio?.Play(OriginalShellRules.BackSound); return; }
            if (Pad.Check(ShellTriggers.Accept, true, true) && menu.FinishedZooming)
            {
                if (OriginalShellRules.LoadSlot(FrontendState.Card, menu.Line, FrontendState.Save, FrontendState.Records,
                        FrontendState.Resources.Data.Challenges, out OriginalSaveGame loaded))
                {
                    FrontendState.Replace(loaded);
                    FrontendState.Settings.ApplyGameState(FrontendState.Save);
                    audio?.Play(OriginalShellRules.AcceptSound);
                    return;
                }
                audio?.Play(OriginalShellRules.DenySound);
            }
            Pad.Clear();
            await frames.Next();
        }
    }

    private async Task SaveGameLoopAsync()
    {
        OriginalMenu menu = new(256, 0, 0, 256, 256, 16) { MeasureText = canvas.TextWidth };
        OriginalShellRules.AddGameSlots(menu, FrontendState.Card,
            FrontendState.Resources.Data.Text[OriginalFrontendData.ReadErrorText],
            FrontendState.Resources.Data.Text[OriginalFrontendData.EmptySlotText]);
        menu.CentreY();
        menu.Zoom(0);
        int repeat = 0;
        while (true)
        {
            DrawZoomMenu(menu, "Save game data", "Select a slot to overwrite.");
            if (smoke?.ShouldAutoBack() == true) { Pad.Inject(ShellTriggers.Back); }
            Pad.Poll();
            if (menu.Update(mask => Pad.Check(mask, false), ref repeat)) audio?.Play(OriginalShellRules.AcceptSound);
            if (Pad.Check(ShellTriggers.Back, true, true)) { audio?.Play(OriginalShellRules.BackSound); return; }
            if (Pad.Check(ShellTriggers.Accept, true, true) && menu.FinishedZooming)
            {
                FrontendState.Save.SaveName = FrontendState.Save.SaveName.Length == 0 ? "SPIDEY" : FrontendState.Save.SaveName;
                OriginalShellRules.SaveSlot(FrontendState.Card, menu.Line, FrontendState.Save, FrontendState.Records,
                    FrontendState.Resources.Data.Challenges);
                FrontendState.CardWrite();
                audio?.Play(OriginalShellRules.AcceptSound);
                return;
            }
            Pad.Clear();
            await frames.Next();
        }
    }

    private async Task<int> SoundLoopAsync()
    {
        OriginalMenu menu = OriginalShellRules.SoundMenu(canvas.TextWidth);
        menu.Zoom(0);
        int repeat = 0;
        while (true)
        {
            canvas.Begin();
            DrawBackground();
            DrawTitleBar(128, 38, "music and sound", 0, 150, -21, 29);
            menu.AdvanceZoomBox(canvas.DrawMenuBox);
            if (menu.FinishedZooming)
            {
                canvas.InstructionalText();
                canvas.Text(256, 48, "left / right adjusts a slider");
                canvas.DefaultText();
                foreach (OriginalMenuLine line in menu.Lines())
                {
                    canvas.Colour(line.Top.R, line.Top.G, line.Top.B);
                    canvas.Text(menu.X, line.Y, line.Entry.Name);
                    if (line.Index <= 2)
                    {
                        int knob = OriginalShellSettings.KnobX(300, FrontendState.Settings.SliderValue(line.Index));
                        canvas.Colour(0x80, 0x80, 0x80);
                        canvas.Text(knob, line.Y, "|");
                    }
                    else if (line.Index == 3)
                    {
                        canvas.Colour(0x6B, 0x5D, 0xA7);
                        canvas.Text(300, line.Y, FrontendState.Settings.BootRomSoundMode == 0 ? "stereo" : "mono");
                    }
                }
            }
            if (smoke?.ShouldAutoBack() == true) Pad.Inject(ShellTriggers.Back);
            Pad.Poll();
            if (menu.Update(mask => Pad.Check(mask, false), ref repeat)) audio?.Play(OriginalShellRules.AcceptSound);
            int direction = Pad.Check(ShellTriggers.Left, false) ? -1 : Pad.Check(ShellTriggers.Right, false) ? 1 : 0;
            if (direction != 0 && menu.Line <= 2 && FrontendState.Settings.StepSlider(menu.Line, direction, FrontendState.Save))
                audio?.Play(OriginalShellRules.AcceptSound);
            if (Pad.Check(ShellTriggers.Accept, true, true) && menu.FinishedZooming)
            {
                if (menu.Line == 3)
                {
                    FrontendState.Settings.ToggleSoundMode(FrontendState.Save);
                    audio?.Play(OriginalShellRules.AcceptSound);
                }
                else if (menu.Line == 4)
                {
                    FrontendState.Settings.ResetLevels(FrontendState.Save);
                    audio?.Play(OriginalShellRules.AcceptSound);
                }
            }
            if (Pad.Check(ShellTriggers.Back, true, true))
            {
                audio?.Play(OriginalShellRules.BackSound);
                return ShellResult.Options;
            }
            Pad.Clear();
            await frames.Next();
        }
    }

    /// <summary>Returns true when Special chose a level and difficulty so Shell_DoShell should enter gameplay.</summary>
    private async Task<bool> SpecialLoopAsync()
    {
        int next = ShellResult.Special;
        while (next != ShellResult.Back)
        {
            if (next == ShellResult.Special)
            {
                next = await NestedMenuLoopAsync("special",
                    OriginalShellRules.SpecialMenu(FrontendState.Save, FrontendState.Cheats, canvas.TextWidth),
                    OriginalShellRules.SpecialResult, allowSmokeBack: true);
                continue;
            }
            if (next == ShellResult.Costumes)
            {
                await MessageScreenAsync("costumes", "Costume viewer is pending its CDummy models.",
                    $"Unlocked mask 0x{FrontendState.Save.CostumeUnlockFlags:X8}.");
                next = ShellResult.Special;
                continue;
            }
            if (next == ShellResult.Credits)
            {
                await MessageScreenAsync("view credits", "Neversoft / Treyarch / Activision", "Press back to return.");
                next = ShellResult.Special;
                continue;
            }
            if (next == ShellResult.Cheats)
            {
                await CheatsLoopAsync();
                next = ShellResult.Special;
                continue;
            }
            if (next == ShellResult.LevelSelect)
            {
                if (await LevelSelectLoopAsync()) return true;
                next = ShellResult.Special;
                continue;
            }
            next = ShellResult.Special;
        }
        return false;
    }

    private async Task CheatsLoopAsync()
    {
        var entry = new OriginalNameEntry("");
        IReadOnlyList<string> bad = FrontendState.Resources.BadWords;
        IReadOnlyList<string> good = FrontendState.Resources.GoodWords;
        string status = "Type a cheat code, then accept.";
        while (true)
        {
            canvas.Begin();
            DrawBackground();
            DrawTitleBar(128, 38, "cheats", 0, 150, -21, 29);
            canvas.InstructionalText();
            canvas.Text(256, 100, status);
            canvas.DefaultText();
            canvas.Text(256, 130, entry.Display);
            if (smoke?.ShouldAutoBack() == true) Pad.Inject(ShellTriggers.Back);
            Pad.Poll();
            foreach (char key in Pad.Typed)
            {
                int? sound = key == '\b' ? entry.Backspace() : entry.Type(key);
                if (sound is int tone) audio?.Play(tone);
            }
            if (Pad.Check(ShellTriggers.Back, true, true)) { audio?.Play(OriginalShellRules.BackSound); return; }
            if (Pad.Check(ShellTriggers.Accept, true, true))
            {
                int Roll(int count) => count <= 0 ? 0 : (int)(Time.GetTicksMsec() % (uint)count);
                (bool finished, string? result, string? replacement) = entry.Accept(bad, good, Roll);
                if (replacement is not null) { entry.Replace(replacement); status = "Nice try."; audio?.Play(OriginalShellRules.DenySound); }
                else if (finished && result is not null)
                {
                    int found = OriginalCheats.Activate(result, FrontendState.Resources.Data.Cheats, FrontendState.Save,
                        FrontendState.Cheats, null);
                    status = found < 0 ? "Unknown or blocked code." : FrontendState.Resources.Data.Cheats[found].Description;
                    audio?.Play(found < 0 ? OriginalShellRules.DenySound : OriginalShellRules.CheatSound);
                    entry = new OriginalNameEntry("");
                }
            }
            Pad.Clear();
            await frames.Next();
        }
    }

    private async Task<bool> LevelSelectLoopAsync()
    {
        while (true)
        {
            OriginalMenu menu = OriginalShellRules.LevelSelectMenu(FrontendState.Save, FrontendState.Resources.Data.Levels,
                FrontendState.Cheats, canvas.TextWidth);
            menu.Zoom(0);
            int repeat = 0;
            while (true)
            {
                DrawZoomMenu(menu, "level select", "Choose a campaign mission.");
                if (smoke?.ShouldAutoBack() == true) Pad.Inject(ShellTriggers.Back);
                Pad.Poll();
                if (menu.Update(mask => Pad.Check(mask, false), ref repeat)) audio?.Play(OriginalShellRules.AcceptSound);
                if (Pad.Check(ShellTriggers.Back, true, true)) { audio?.Play(OriginalShellRules.BackSound); return false; }
                if (Pad.Check(ShellTriggers.Accept, true, true) && menu.FinishedZooming)
                {
                    OriginalShellRules.ApplyLevelSelection(FrontendState.Save, FrontendState.Resources.Data.Levels, menu.Selected.Name);
                    FrontendState.Save.HasGame = 1;
                    audio?.Play(OriginalShellRules.AcceptSound);
                    if (FrontendState.Cheats.LevelSelect != 0)
                    {
                        if (!await DifficultyLoopAsync(newGame: false)) break;
                        return true;
                    }
                    return true;
                }
                Pad.Clear();
                await frames.Next();
            }
        }
    }

    private async Task GalleryLoopAsync()
    {
        int next = ShellResult.Gallery;
        while (next != ShellResult.Back)
        {
            if (next == ShellResult.Gallery)
            {
                next = await NestedMenuLoopAsync("gallery", OriginalShellRules.GalleryMenu(canvas.TextWidth),
                    OriginalShellRules.GalleryResult, allowSmokeBack: true);
                continue;
            }
            string title = next switch
            {
                ShellResult.Characters => "character viewer",
                ShellResult.Movies => "movie viewer",
                ShellResult.Comics => "comic collection",
                ShellResult.Covers => "game covers",
                ShellResult.Storyboards => "storyboards",
                _ => "gallery"
            };
            await MessageScreenAsync(title, "Viewer content is pending its shell models and media.",
                "Press back to return to the gallery.");
            next = ShellResult.Gallery;
        }
    }

    /// <summary>DoShell_TrainingChooser: high-score browse returns null; training returns a mission name when accepted.</summary>
    private async Task<string?> TrainingChooserLoopAsync(bool highScores)
    {
        OriginalMenu menu = OriginalShellRules.TrainingChooserMenu(highScores, FrontendState.Records,
            FrontendState.Resources.Data.Challenges, canvas.TextWidth);
        menu.Zoom(0);
        int repeat = 0;
        while (true)
        {
            canvas.Begin();
            DrawBackground();
            DrawTitleBar(128, 38, highScores ? "High Scores" : "training", 0, 150, -21, 29);
            menu.AdvanceZoomBox(canvas.DrawMenuBox);
            if (menu.FinishedZooming)
            {
                canvas.InstructionalText();
                if (!highScores)
                {
                    canvas.Text(256, 57, "select the type of opponent");
                    canvas.Text(256, 69, "you wish to train against!");
                }
                canvas.DefaultText();
                foreach (OriginalMenuLine line in menu.Lines())
                {
                    canvas.Colour(line.Top.R, line.Top.G, line.Top.B);
                    canvas.Text(menu.X, line.Y, line.Entry.Name);
                }
                if (highScores && menu.FinishedZooming) DrawHighScoreRows(menu.Line);
                else if (!highScores && menu.FinishedZooming) DrawTrainingBlurb(menu);
            }
            if (smoke?.ShouldAutoBack() == true) Pad.Inject(ShellTriggers.Back);
            Pad.Poll();
            if (menu.Update(mask => Pad.Check(mask, false), ref repeat)) audio?.Play(OriginalShellRules.AcceptSound);
            if (Pad.Check(ShellTriggers.Back, true, true)) { audio?.Play(OriginalShellRules.BackSound); return null; }
            if (Pad.Check(ShellTriggers.Accept, true, true) && menu.FinishedZooming)
            {
                if (menu.ChoiceIs("? ? ? ?")) { audio?.Play(OriginalShellRules.DenySound); }
                else if (highScores) audio?.Play(OriginalShellRules.AcceptSound);
                else
                {
                    audio?.Play(OriginalShellRules.AcceptSound);
                    // Training arenas reuse campaign rooftops until dedicated TRN missions are wired.
                    return "l1a1_t";
                }
            }
            Pad.Clear();
            await frames.Next();
        }
    }

    private void DrawHighScoreRows(int opponent)
    {
        canvas.Font = FrontendFont.Small;
        canvas.Shadows = false;
        int y = 160;
        for (int challenge = 0; challenge < FrontendState.Resources.Data.Challenges.Count; challenge++)
        {
            OriginalChallenge entry = FrontendState.Resources.Data.Challenges[challenge];
            if (entry.AreaId != opponent) continue;
            canvas.Colour(0x6B, 0x5D, 0xA7);
            canvas.Text(256, y, entry.Title);
            y += 12;
            for (int row = 0; row < OriginalHighScores.RowsPerChallenge; row++)
            {
                if (FrontendState.Records.Row(challenge, row) is not { } score) continue;
                canvas.Colour(0x80, 0x80, 0x80);
                canvas.Text(200, y, score.Initials);
                canvas.Text(320, y, score.Score.ToString());
                y += 10;
            }
            break;
        }
        canvas.DefaultText();
        canvas.Shadows = true;
    }

    private void DrawTrainingBlurb(OriginalMenu menu)
    {
        canvas.Font = FrontendFont.Small;
        canvas.Shadows = false;
        canvas.Colour(0x6B, 0x5D, 0xA7);
        string[] lines = menu.Line switch
        {
            0 => ["the henchmen are on the lookout for", "spidey and armed with two hand guns!"],
            1 => ["the thugs are high-tech bank robbers", "armed with laser guns!"],
            2 when !menu.ChoiceIs("? ? ? ?") => ["the lizardmen are a fierce result", "of a twisted experiment!"],
            3 when !menu.ChoiceIs("? ? ? ?") => ["the symbiotes are created from", "carnage's alien symbiote!"],
            _ => []
        };
        if (lines.Length > 0) { canvas.Text(256, 185, lines[0]); canvas.Text(256, 200, lines[1]); }
        canvas.DefaultText();
        canvas.Shadows = true;
    }

    private async Task<int> NestedMenuLoopAsync(string title, OriginalMenu menu, Func<OriginalMenu, int> accept,
        bool allowSmokeBack)
    {
        menu.Zoom(0);
        int repeat = 0;
        while (true)
        {
            DrawZoomMenu(menu, title, null);
            if (allowSmokeBack && smoke?.ShouldAutoBack() == true) Pad.Inject(ShellTriggers.Back);
            else if (smoke?.ShouldAutoAcceptNested() == true && menu.FinishedZooming) Pad.Inject(ShellTriggers.Accept);
            Pad.Poll();
            if (menu.Update(mask => Pad.Check(mask, false), ref repeat)) audio?.Play(OriginalShellRules.AcceptSound);
            if (Pad.Check(ShellTriggers.Back, true, true)) { audio?.Play(OriginalShellRules.BackSound); return ShellResult.Back; }
            if (Pad.Check(ShellTriggers.Accept, true, true) && menu.FinishedZooming)
            {
                audio?.Play(OriginalShellRules.AcceptSound);
                return accept(menu);
            }
            Pad.Clear();
            await frames.Next();
        }
    }

    private async Task<int> MessageScreenAsync(string title, string line1, string line2)
    {
        while (true)
        {
            canvas.Begin();
            DrawBackground();
            DrawTitleBar(128, 38, title, 0, 150, -21, 29);
            canvas.InstructionalText();
            canvas.Text(256, 110, line1);
            canvas.Text(256, 125, line2);
            if (smoke?.ShouldAutoBack() == true) Pad.Inject(ShellTriggers.Back);
            Pad.Poll();
            if (Pad.Check(ShellTriggers.Back, true, true) || Pad.Check(ShellTriggers.Accept, true, true))
            {
                audio?.Play(OriginalShellRules.BackSound);
                return ShellResult.Back;
            }
            Pad.Clear();
            await frames.Next();
        }
    }

    private void DrawZoomMenu(OriginalMenu menu, string title, string? instruction)
    {
        canvas.Begin();
        DrawBackground();
        DrawTitleBar(128, 38, title, 0, 150, -21, 29);
        menu.AdvanceZoomBox(canvas.DrawMenuBox);
        if (!menu.FinishedZooming) return;
        if (instruction is not null)
        {
            canvas.InstructionalText();
            canvas.Text(256, 48, instruction);
        }
        canvas.DefaultText();
        foreach (OriginalMenuLine line in menu.Lines())
        {
            canvas.Colour(line.Top.R, line.Top.G, line.Top.B);
            canvas.Justify = menu.Justification;
            canvas.Text(menu.X, line.Y, line.Entry.Name);
        }
        canvas.Justify = 0;
    }
}
