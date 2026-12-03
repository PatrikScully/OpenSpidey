using Godot;
using OpenSpidey.Core.Frontend;
using OpenSpidey.Core.Missions;

namespace OpenSpidey.Game.Gameplay;

/// <summary>
/// Front_Update 0x440F00 in-game pause: Start opens Continue / Restart level / Quit; Quit asks yes/no
/// (Yes at 0x54B77C quits with LevelExitReason.QuitLevel → shell). Skip-to-restart stays off until named
/// restart lists are wired.
/// </summary>
public partial class GodotPauseMenu : CanvasLayer
{
    private enum Screen { Closed, Main, ConfirmQuit }

    private readonly GameSessionState application;
    private readonly GodotLevelLifecycle lifecycle;
    private readonly IReadOnlyDictionary<uint, string> text;
    private readonly Func<bool> allowPause;
    private readonly Label title = new();
    private readonly Label prompt = new();
    private readonly VBoxContainer entries = new();
    private readonly List<Button> buttons = [];
    private Screen screen = Screen.Closed;
    private int line;

    public bool IsOpen => screen != Screen.Closed;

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
    }

    public override void _Ready()
    {
        var center = new CenterContainer { Name = "PauseCenter" };
        center.SetAnchorsAndOffsetsPreset(Control.LayoutPreset.FullRect);
        AddChild(center);
        var panel = new VBoxContainer { Name = "PausePanel" };
        panel.AddThemeConstantOverride("separation", 12);
        center.AddChild(panel);
        title.HorizontalAlignment = HorizontalAlignment.Center;
        title.AddThemeColorOverride("font_color", new Color(0x7F / 255f, 0x19 / 255f, 0x21 / 255f));
        panel.AddChild(title);
        prompt.HorizontalAlignment = HorizontalAlignment.Center;
        prompt.Visible = false;
        panel.AddChild(prompt);
        entries.AddThemeConstantOverride("separation", 8);
        panel.AddChild(entries);
    }

    public override void _UnhandledInput(InputEvent @event)
    {
        if (lifecycle.ExitReason != LevelExitReason.Running || @event.IsEcho()) return;
        if (@event.IsActionPressed("ui_cancel"))
        {
            if (screen == Screen.ConfirmQuit) { ShowMain(); GetViewport().SetInputAsHandled(); }
            else if (screen == Screen.Main) { Continue(); GetViewport().SetInputAsHandled(); }
            return;
        }
        // Front_Update: PCSHELL_CheckTriggers(0x40040) — Start / Enter (source_pad_start).
        if (!@event.IsActionPressed("source_pad_start")) return;
        if (screen == Screen.Closed)
        {
            if (!allowPause()) return;
            OpenMain();
        }
        else if (screen == Screen.Main) Continue();
        else ShowMain();
        GetViewport().SetInputAsHandled();
    }

    public override void _Process(double delta)
    {
        if (screen == Screen.Closed) return;
        if (Input.IsActionJustPressed("ui_up") || Input.IsActionJustPressed("ui_down"))
        {
            int deltaLine = Input.IsActionJustPressed("ui_up") ? -1 : 1;
            if (buttons.Count == 0) return;
            line = (line + deltaLine + buttons.Count) % buttons.Count;
            buttons[line].GrabFocus();
        }
    }

    private void OpenMain()
    {
        application.FrontPauseState = 1;
        GetTree().Paused = true;
        ShowMain();
        Visible = true;
    }

    private void ShowMain()
    {
        screen = Screen.Main;
        title.Text = text[OriginalFrontendData.PausedText];
        prompt.Visible = false;
        Rebuild(
            (text[OriginalFrontendData.ContinueText], Continue),
            (text[OriginalFrontendData.RestartLevelText], RestartLevel),
            (text[OriginalFrontendData.QuitText], AskQuit));
    }

    private void AskQuit()
    {
        screen = Screen.ConfirmQuit;
        title.Text = text[OriginalFrontendData.PausedText];
        prompt.Text = text[OriginalFrontendData.ReallyQuitText];
        prompt.Visible = true;
        // OriginalFrontendData YesText is the 0x54B77C slot Front_Update compares for quit.
        Rebuild(
            (text[OriginalFrontendData.YesText], QuitToShell),
            (text[OriginalFrontendData.NoText], ShowMain));
    }

    private void Continue() => Close(resumeAudio: true);

    private void RestartLevel()
    {
        Close(resumeAudio: false);
        lifecycle.RequestExit((int)LevelExitReason.RestartFromBeginning);
    }

    private void QuitToShell()
    {
        Close(resumeAudio: false);
        lifecycle.RequestExit((int)LevelExitReason.QuitLevel);
    }

    private void Close(bool resumeAudio)
    {
        screen = Screen.Closed;
        Visible = false;
        application.FrontPauseState = 0;
        GetTree().Paused = false;
        ClearButtons();
        _ = resumeAudio;
    }

    private void Rebuild(params (string Label, Action Action)[] items)
    {
        ClearButtons();
        line = 0;
        foreach ((string label, Action action) in items)
        {
            var button = new Button { Text = label, FocusMode = Control.FocusModeEnum.All };
            Action captured = action;
            button.Pressed += () => captured();
            entries.AddChild(button);
            buttons.Add(button);
        }
        if (buttons.Count > 0) buttons[0].GrabFocus();
    }

    private void ClearButtons()
    {
        buttons.Clear();
        foreach (Node child in entries.GetChildren()) child.QueueFree();
    }
}
