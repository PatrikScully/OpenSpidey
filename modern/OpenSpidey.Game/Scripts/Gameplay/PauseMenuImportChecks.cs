using Godot;
using OpenSpidey.Core.Missions;
namespace OpenSpidey.Game.Gameplay;
/// <summary>
/// Drives the real pause menu through synthetic input: geometry from Front_Update, the menubox and
/// glyph draws once zoomed, Start to close, face buttons on Continue and Quit, and cancel back out.
/// </summary>
internal static class PauseMenuImportChecks
{
    public static async Task VerifyAsync(StoryLevelSession scene, SceneTree tree)
    {
        TaskCompletionSource started = new();
        void OnStarted() => started.TrySetResult();
        scene.GameplayStarted += OnStarted;
        await started.Task;
        scene.GameplayStarted -= OnStarted;
        GodotPauseMenu menu = scene.PauseMenu ?? throw new InvalidDataException("Gameplay started without creating the pause menu.");
        if (menu.IsOpen || tree.Paused) throw new InvalidDataException("The pause menu must start closed and unpaused.");
        // Front_Update case 0: four entries with "skip to restart" off, mY = (240 - height) / 2 + 5, yes/no at 0x74.
        if (menu.MainMenu.Entries.Count != 4 || menu.MainMenu.Entries[1].Enabled || menu.MainMenu.Y != 109 || menu.ConfirmMenu.Y != 0x74)
            throw new InvalidDataException("The pause menu entries or geometry do not match Front_Update.");
        await Frames(scene, tree, 2);
        await Tap(scene, tree, Key.Enter);
        if (!menu.IsOpen || menu.Current != GodotPauseMenu.Screen.Main || !tree.Paused)
            throw new InvalidDataException("Start must open the pause menu and pause the tree.");
        await Frames(scene, tree, 40);
        if (menu.Canvas.GlyphDraws == 0 || menu.Canvas.QuadDraws == 0)
            throw new InvalidDataException("The opened pause menu drew neither glyphs nor menubox quads.");
        await Tap(scene, tree, Key.Enter);
        if (menu.IsOpen || tree.Paused) throw new InvalidDataException("Start must close the pause menu again.");
        await Tap(scene, tree, Key.Enter);
        await Frames(scene, tree, 40);
        // Face buttons act on the selected line: Continue closes without touching the exit reason.
        await Tap(scene, tree, Key.Space);
        if (menu.IsOpen || scene.Application.ExitReason != LevelExitReason.Running)
            throw new InvalidDataException("Confirming Continue must close the menu and keep the mission running.");
        await Tap(scene, tree, Key.Enter);
        await Frames(scene, tree, 40);
        await Tap(scene, tree, Key.Down);
        await Tap(scene, tree, Key.Down);
        if (menu.MainMenu.Line != 3) throw new InvalidDataException("Down must skip the disabled entry and land on Quit.");
        await Tap(scene, tree, Key.Space);
        if (menu.Current != GodotPauseMenu.Screen.ConfirmQuit || !tree.Paused)
            throw new InvalidDataException("Quit must open the yes/no confirmation and stay paused.");
        await Frames(scene, tree, 40);
        if (menu.Canvas.GlyphDraws == 0) throw new InvalidDataException("The quit confirmation drew no glyphs.");
        await Tap(scene, tree, Key.Escape);
        if (menu.Current != GodotPauseMenu.Screen.Main || !tree.Paused)
            throw new InvalidDataException("Cancel must return from the confirmation to the main pause menu.");
        await Tap(scene, tree, Key.Enter);
        if (menu.IsOpen || tree.Paused || scene.Application.ExitReason != LevelExitReason.Running)
            throw new InvalidDataException("Closing the pause menu must resume the mission without exiting.");
        GD.Print("PASS: pause menu geometry, menubox and glyph draws, Start open/close, Continue, quit confirmation and cancel.");
        tree.Quit();
    }
    private static async Task Frames(StoryLevelSession scene, SceneTree tree, int count)
    {
        for (int index = 0; index < count; index++)
            await scene.ToSignal(tree, SceneTree.SignalName.ProcessFrame);
    }
    private static async Task Tap(StoryLevelSession scene, SceneTree tree, Key key)
    {
        Input.ParseInputEvent(new InputEventKey { PhysicalKeycode = key, Keycode = key, Pressed = true });
        await Frames(scene, tree, 1);
        Input.ParseInputEvent(new InputEventKey { PhysicalKeycode = key, Keycode = key, Pressed = false, Echo = false });
        await Frames(scene, tree, 1);
    }
}
