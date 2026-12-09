using Godot;
using OpenSpidey.Core.Frontend;
using OpenSpidey.Core.Missions;
using OpenSpidey.Game.Frontend;
namespace OpenSpidey.Game.Gameplay;
/// <summary>
/// Front_Update 0x440F00 in-game pause, drawn the way Front_Display does: "Paused" at (256, 50) in
/// 0x7F1921 over the shell menubox and CMenu entries. Start opens Continue / Restart level / Quit;
/// Quit asks yes/no and the "yes" entry at 0x54B77C quits with LevelExitReason.QuitLevel → shell.
/// The original also adds a "skip to restart" entry, but its enable flag 0x60CFDC is zero-initialised
/// and no code in SpideyPC.exe ever writes it (checked with xrefs in IDA), so EntryOff keeps that line
/// invisible and the case-2 restart-point submenu is unreachable in the shipped game, so the port
/// keeps the entry off too.
/// </summary>
public partial class GodotPauseMenu : CanvasLayer
{
    internal enum Screen { Closed, Main, ConfirmQuit }
    private readonly GameSessionState application;
    private readonly GodotLevelLifecycle lifecycle;
    private readonly IReadOnlyDictionary<uint, string> text;
    private readonly Func<bool> allowPause;
    private readonly FrontendCanvas canvas;
    private readonly OriginalMenu menu;
    private readonly OriginalMenu yesNo;
    private int repeat;
    private Screen screen = Screen.Closed;
    public bool IsOpen => screen != Screen.Closed;
    internal Screen Current => screen;
    internal FrontendCanvas Canvas => canvas;
    internal OriginalMenu MainMenu => menu;
    internal OriginalMenu ConfirmMenu => yesNo;
    public GodotPauseMenu(GameSessionState application, GodotLevelLifecycle lifecycle, IReadOnlyDictionary<uint, string> text,
        Func<bool>? allowPause = null)
    {
        this.application = application ?? throw new ArgumentNullException(nameof(application));
        this.lifecycle = lifecycle ?? throw new ArgumentNullException(nameof(lifecycle));
        this.text = text ?? throw new ArgumentNullException(nameof(text));
        this.allowPause = allowPause ?? (() => true);
        Name = "PauseMenu";
        Layer = 80;
        ProcessMode = ProcessModeEnum.Always;
        Visible = false;
        // The shell owns these resources; Initialise is a no-op once the frontend ran.
        FrontendState.Initialise();
        FrontendResources resources = FrontendState.Resources;
        canvas = FrontendCanvas.Create(resources.NormalFont);
        canvas.BindMenuBox(resources.MenuBoxFrames, resources.MenuBoxSlices, resources.Texture);
        canvas.Name = "PauseCanvas";
        AddChild(canvas);
        // Front_Update case 0: CMenu(256, 0, 0, 256, 256, 16) with mY = (240 - GetMenuHeight()) / 2 + 5.
        menu = new(256, 0, 0, 256, 256, 16) { MeasureText = canvas.TextWidth };
        menu.Add(text[OriginalFrontendData.ContinueText]);
        menu.Add(text[OriginalFrontendData.SkipToRestartText]);
        menu.EntryOff(text[OriginalFrontendData.SkipToRestartText]);
        menu.Add(text[OriginalFrontendData.RestartLevelText]);
        menu.Add(text[OriginalFrontendData.QuitText]);
        menu.CentreY();
        menu.Y += 5;
        // pYesNoMenu from Front_Init: CMenu(256, 0, 0, 256, 256, 16), mY 0x74, "no" added before "yes".
        yesNo = new(256, 0x74, 0, 256, 256, 16) { MeasureText = canvas.TextWidth, Pulse = true };
        yesNo.Add(text[OriginalFrontendData.NoText]);
        yesNo.Add(text[OriginalFrontendData.YesText]);
    }
    public override void _UnhandledInput(InputEvent @event)
    {
        if (lifecycle.ExitReason != LevelExitReason.Running || @event.IsEcho()) return;
        // Front_Update: primaryConfirm 0x40040 (source_pad_start), confirmPressed also 0x10010
        // (source_pad_cross), cancelTrigger 0x20220 (ui_cancel).
        bool primary = @event.IsActionPressed("source_pad_start");
        bool confirm = primary || @event.IsActionPressed("source_pad_cross");
        bool cancel = @event.IsActionPressed("ui_cancel");
        if (!primary && !confirm && !cancel) return;
        if (screen == Screen.Closed)
        {
            if (primary && allowPause()) OpenMain();
            GetViewport().SetInputAsHandled();
            return;
        }
        if (screen == Screen.Main)
        {
            // Case 1: Start always closes the menu; face buttons act on the selected line.
            if (primary) Continue();
            else if (menu.ChoiceIs(text[OriginalFrontendData.ContinueText])) Continue();
            else if (menu.ChoiceIs(text[OriginalFrontendData.RestartLevelText])) RestartLevel();
            else if (menu.ChoiceIs(text[OriginalFrontendData.QuitText])) AskQuit();
        }
        else
        {
            // Case 3: Start closes without quitting, "yes" quits, cancel returns to the main menu.
            if (primary) Continue();
            else if (confirm && yesNo.ChoiceIs(text[OriginalFrontendData.YesText])) QuitToShell();
            else if (cancel) BackToMain();
        }
        GetViewport().SetInputAsHandled();
    }
    public override void _Process(double delta)
    {
        if (screen == Screen.Closed) return;
        OriginalMenu active = screen == Screen.Main ? menu : yesNo;
        canvas.Begin();
        active.AdvanceZoomBox(canvas.DrawMenuBox);
        if (active.FinishedZooming)
        {
            canvas.DefaultText();
            canvas.Colour(0x7F, 0x19, 0x21);
            canvas.Text(256, 50, text[OriginalFrontendData.PausedText]);
            if (screen == Screen.ConfirmQuit)
            {
                canvas.Colour(0x4D, 0x53, 0x69);
                canvas.Text(256, 75, text[OriginalFrontendData.ReallyQuitText]);
            }
            foreach (OriginalMenuLine line in active.Lines())
            {
                canvas.Colour(line.Top.R, line.Top.G, line.Top.B);
                canvas.Text(active.X, line.Y, line.Entry.Name);
            }
        }
        // The move sound 0x29 has no level-side SFX owner yet, so the return value is unused.
        _ = active.Update(Held, ref repeat);
    }
    private bool Held(int mask) => mask switch
    {
        OriginalMenu.UpOrDown => Input.IsActionPressed("ui_up") || Input.IsActionPressed("ui_down"),
        OriginalMenu.Up => Input.IsActionPressed("ui_up"),
        OriginalMenu.Down => Input.IsActionPressed("ui_down"),
        _ => false
    };
    private void OpenMain()
    {
        application.FrontPauseState = 1;
        GetTree().Paused = true;
        screen = Screen.Main;
        menu.SetLine(0);
        menu.Zoom(0);
        Visible = true;
    }
    private void AskQuit()
    {
        screen = Screen.ConfirmQuit;
        yesNo.SetLine(0);
        yesNo.Zoom(0);
    }
    private void BackToMain()
    {
        screen = Screen.Main;
        menu.Zoom(0);
    }
    private void Continue() => Close();
    private void RestartLevel()
    {
        Close();
        lifecycle.RequestExit((int)LevelExitReason.RestartFromBeginning);
    }
    private void QuitToShell()
    {
        Close();
        lifecycle.RequestExit((int)LevelExitReason.QuitLevel);
    }
    private void Close()
    {
        screen = Screen.Closed;
        Visible = false;
        application.FrontPauseState = 0;
        GetTree().Paused = false;
    }
}
