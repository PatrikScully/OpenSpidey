using OpenSpidey.Core.Cameras;
using OpenSpidey.Core.Mathematics;
using OpenSpidey.Core.Player;
using OpenSpidey.Game.Import;
using OpenSpidey.Game.World;

namespace OpenSpidey.Game.Player;

public partial class PlayerFollowCamera
{
    private bool normalPlacementActive;
    private NormalPlacementHost? normalPlacementHost;
    /// <summary>The session's original line-query owner. Without it the camera never pulls in against terrain.</summary>
    public Func<GodotActorWorldQuery?>? SourceWorld { get; set; }
    public bool TerrainObstructed => normalPlacementActive && ScriptRig.ModeState.CollisionFlag != 0;

    /// <summary>Source AI mode3: CM_Normal desired pose, then 416B10 slerp, terrain pull-in and smoothed distance.</summary>
    private void AdvanceSourceNormalPlacement()
    {
        EnterSourceNormalPlacement();
        CameraNormalProjectionCache cache = SourceProjectionCache ??= new();
        SourceNormalPlacement.Heading = HeadingTransition.Heading;
        SourceNormalPlacement.Focus = Tripod.Position;
        SourceNormalPlacement.CalculateNormal(cache);
        if (SourceNormalPlacement.Heading != HeadingTransition.Heading)
        {
            HeadingTransition.Heading = SourceNormalPlacement.Heading;
            ApplySourceOrbitHeading();
        }
        CameraModeState state = ScriptRig.ModeState;
        state.DesiredRotation = SourceNormalPlacement.DesiredRotation;
        CameraPlacement.Move(state, cache, Tripod.Position, ScriptRig.Offset, SourceNormalPlacement.Pitch, SourceNormalPlacement.Roll,
            tripodPresent: true, Tripod.TrackingEnabled, postWaterEffect: false, normalPlacementHost ??= new(this), hideItems: null);
    }

    private void ApplySourceNormalPose()
    {
        EnterSourceNormalPlacement();
        CameraModeState state = ScriptRig.ModeState;
        GlobalPosition = PsxCoordinates.FixedWorldPosition(state.Position);
        GlobalBasis = PsxCoordinates.CharacterTransform(state.DisplayRotation.ToMatrix()).Basis.Orthonormalized();
    }

    /// <summary>Another camera owner moved the node; the source mode3 state resumes from that displayed pose.</summary>
    private void EnterSourceNormalPlacement()
    {
        if (normalPlacementActive) return;
        CameraModeState state = ScriptRig.ModeState;
        state.Position = SourcePosition;
        state.CurrentRotation = state.DisplayRotation = FixedQuaternion.FromMatrix(PsxCoordinates.OriginalRotation(GlobalBasis));
        normalPlacementActive = true;
    }

    private void LeaveSourceNormalPlacement() => normalPlacementActive = false;

    private sealed class NormalPlacementHost(PlayerFollowCamera camera) : ICameraPlacementHost
    {
        private GodotPlayer Player => camera.Target;

        public CameraLineHit? CameraLineToItem(FixedVector3 start, FixedVector3 end)
        {
            if (camera.SourceWorld?.Invoke() is not { } world) return null;
            world.CameraCollisionCheck = true;
            try
            {
                if (world.Trace(start, end, includeEnvironmentalActors: true) is not { } hit) return null;
                var normal = GodotImpactWebNativeHost.Normal(hit);
                return new(PlayerLookaroundCameraSetup.SourceLineLength(start, hit.Position), hit.Position, normal.X, normal.Y, normal.Z);
            }
            finally { world.CameraCollisionCheck = false; }
        }
        public bool PlayerActionLocked => Player.Combat.State.Field8E8 != 0;
        public bool PlayerMoving => (Player.Controller.Velocity.X | Player.Controller.Velocity.Z) != 0;
        public bool PlayerHiddenWhenFar => Player.Combat.State.SuitArmorEnabled != 0;
        public short PlayerEffectiveHeading() => Player.Controller.Orientation.GetEffectiveHeading(Player.Controller.OnWall);
        public void HidePlayer() => Player.ActorState.ItemFlags |= 0x800;
        public void ShowPlayer() => Player.ActorState.ItemFlags &= unchecked((ushort)~0x800);
        public void SetCameraAngle(short heading) => camera.SetCameraAngle(heading, 0);
    }
}
