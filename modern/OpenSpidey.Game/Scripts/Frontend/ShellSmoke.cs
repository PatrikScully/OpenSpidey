using Godot;
using OpenSpidey.Core.Frontend;
using OpenSpidey.Core.Saves;
using OpenSpidey.Game.Gameplay;

namespace OpenSpidey.Game.Frontend;

/// <summary>
/// Headless shell-smoke driver. Default: Enter on the title, accept new game and the default difficulty, then the level start.
/// With menu coverage: walk High Scores / Options / Gallery / Special / Training (back each time) before New Game, proving
/// High Scores is not quit.
/// </summary>
public sealed class ShellSmoke(bool menuOnly, bool menuCoverage = false)
{
    public enum Stage { None, Legal, Title }
    private Stage reached;
    public bool MenuOnly { get; } = menuOnly;
    public bool MenuCoverage { get; } = menuCoverage;
    public int TitleFrames { get; set; }
    public int MenuFrames { get; set; }
    private int difficultyQuads = -1;
    private int coverageStep;
    private int nestedFrames;
    private bool highScoresOpened;
    private readonly List<int> acceptedTypes = [];

    public void Reached(Stage stage)
    {
        if (stage != reached + 1) throw new InvalidOperationException($"Shell smoke reached {stage} after {reached}.");
        reached = stage;
    }

    public void MainMenuAccepted(int type)
    {
        if (reached != Stage.Title) throw new InvalidOperationException("Shell smoke reached the main menu without the legal and title screens.");
        acceptedTypes.Add(type);
        if (MenuCoverage)
        {
            if (type == ShellResult.HighScores) highScoresOpened = true;
            if (type == ShellResult.NewGame)
            {
                if (!highScoresOpened)
                    throw new InvalidOperationException("Shell smoke expected High Scores to open before New Game (quit must not fire on type 6).");
                int[] required = [ShellResult.HighScores, ShellResult.Options, ShellResult.Gallery, ShellResult.Special,
                    ShellResult.Training, ShellResult.NewGame];
                if (!required.All(acceptedTypes.Contains))
                    throw new InvalidOperationException($"Shell smoke missed menu types; saw [{string.Join(',', acceptedTypes)}].");
                return;
            }
            return;
        }
        if (type != ShellResult.NewGame)
            throw new InvalidOperationException($"Shell smoke expected the empty-save main menu to start on new game (1), got {type}.");
    }

    /// <summary>Drive main-menu navigation for coverage, or accept New Game on the first frame.</summary>
    public bool DriveMainMenu(OriginalMainMenu menu, FrontendInput pad)
    {
        MenuFrames++;
        if (!MenuCoverage)
        {
            if (MenuFrames == 2) { pad.Inject(ShellTriggers.Accept); return true; }
            return false;
        }
        // Hover the next uncovered type, accept; nested loops auto-back.
        int[] order = [ShellResult.HighScores, ShellResult.Options, ShellResult.Gallery, ShellResult.Special,
            ShellResult.Training, ShellResult.NewGame];
        if (coverageStep >= order.Length) return false;
        int wanted = order[coverageStep];
        if (MenuFrames % 4 == 1)
        {
            for (int line = 0; line < 8; line++)
                if (FrontendState.Resources.Data.MainMenu[line].Type == wanted) { menu.Hover(line); break; }
        }
        if (MenuFrames % 4 == 3)
        {
            pad.Inject(ShellTriggers.Accept);
            coverageStep++;
            nestedFrames = 0;
            return true;
        }
        return false;
    }

    public bool ShouldAutoBack()
    {
        if (!MenuCoverage || coverageStep == 0) return false;
        // After accepting a nested menu, back out after a few frames so the next main-menu item can run.
        if (acceptedTypes.Count == 0) return false;
        int last = acceptedTypes[^1];
        if (last is ShellResult.NewGame or ShellResult.Continue or ShellResult.Quit) return false;
        nestedFrames++;
        return nestedFrames > 8;
    }

    public bool ShouldAutoAcceptNested() => false;

    /// <summary>Background, eight border frames and the fill of PShell_DrawMenuBox.</summary>
    public bool DifficultyZoomed(int quads)
    {
        if (difficultyQuads >= 0) return false;
        if (quads < 10) throw new InvalidOperationException($"The difficulty zoom drew {quads} polys; the menubox needs eight frames and its fill.");
        difficultyQuads = quads;
        return true;
    }

    public void Finish(OriginalSaveGame save)
    {
        if (difficultyQuads < 0) throw new InvalidOperationException("The difficulty menubox never finished zooming.");
        if (save.LevelName != "l1a1_t" || save.HasGame == 0 || save.Difficulty != 2)
            throw new InvalidOperationException($"New game did not seal gSaveGame (level {save.LevelName}, difficulty {save.Difficulty}).");
        if (MenuCoverage && !highScoresOpened)
            throw new InvalidOperationException("High Scores never opened; type 6 was still treated as quit.");
    }
}

/// <summary>Survives the scene change and proves the shell-selected story level reached gameplay.</summary>
public partial class ShellBootSmoke : Node
{
    private readonly string missionName = "";
    private readonly int difficulty;
    private const ulong TimeoutMsec = 300_000;
    private const int FramesAfterStart = 60;
    private readonly ulong started = Time.GetTicksMsec();
    private StoryLevelSession? story;
    private int framesAfterStart = -1;

    public ShellBootSmoke() { }
    public ShellBootSmoke(string missionName, int difficulty) => (this.missionName, this.difficulty) = (missionName, difficulty);

    public override void _Ready() => ProcessMode = ProcessModeEnum.Always;

    public override void _PhysicsProcess(double delta)
    {
        try
        {
            if (Time.GetTicksMsec() - started > TimeoutMsec) throw new TimeoutException("The shell-selected level did not start gameplay.");
            if (story is null)
            {
                story = GetTree().CurrentScene?.GetNodeOrNull<StoryLevelSession>("StoryMission");
                if (story is null) return;
                story.GameplayStarted += Started;
            }
            if (story.Failure is { } failure) throw new InvalidOperationException("The shell-selected level failed.", failure);
            if (framesAfterStart < 0) return;
            if (++framesAfterStart < FramesAfterStart) return;
            GD.Print($"Shell boot reached {story.Application.MissionName} gameplay at difficulty {story.Application.Difficulty}.");
            GetTree().Quit();
        }
        catch (Exception exception)
        {
            GD.PushError(exception.ToString());
            GetTree().Quit(1);
        }
    }

    private void Started()
    {
        GameSessionState application = story!.Application;
        if (!application.MissionName.Equals(missionName, StringComparison.OrdinalIgnoreCase) ||
            !string.Equals(application.SceneAsset, "data/L1A1_G.psx", StringComparison.OrdinalIgnoreCase) ||
            application.Difficulty != difficulty || story.Player is null || story.Checkpoints.Current is null)
        {
            GD.PushError($"Shell boot started {application.MissionName} ({application.SceneAsset}) at difficulty {application.Difficulty}.");
            GetTree().Quit(1);
            return;
        }
        framesAfterStart = 0;
    }
}
