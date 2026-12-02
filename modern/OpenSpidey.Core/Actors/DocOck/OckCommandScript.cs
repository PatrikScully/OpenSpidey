using System.Buffers.Binary;
using OpenSpidey.Core.Actors.Cinematics;
using OpenSpidey.Core.Mathematics;

namespace OpenSpidey.Core.Actors.DocOck;

/// <summary>A CDocOc/CSuperDocOck command block (GetNewCommandBlock): type plus the words that follow the length.</summary>
public sealed class OckCommandBlock(int type, params int[] data)
{
    public int Type { get; } = type;
    public int[] Data { get; } = data;
}

/// <summary>The command-script registers of CDocOc (0x49D..0x4B4) and CSuperDocOck (0x338..0x350).</summary>
public interface IOckCommandScriptState
{
    byte ScriptRunning { get; set; }
    int ScriptClock { get; set; }
    byte ScriptReading { get; set; }
    int ScriptCursor { get; set; }
    List<OckCommandBlock> CommandBlocks { get; }
    int Field4B0 { get; set; }
    int SkipNode { get; set; }
    int Field21E { get; }
}

public interface IOckCommandHost
{
    ActorBodyMotion Body { get; }
    /// <summary>CItem 0x12A.</summary>
    int AnimationId { get; }
    /// <summary>CItem 0x128 (signed).</summary>
    int AnimationFrame { get; }
    /// <summary>CItem 0x142.</summary>
    bool AnimationFinished { get; }
    int ElapsedTicks { get; }
    ushort ItemFlags { get; set; }
    /// <summary>CBody 0x44 input/signal flags; bit 0 is the pulse a type-15 block waits for.</summary>
    ushort PendingSignals { get; set; }
    /// <summary>submarinerDieRelated (0x60CFC4), the death/cinema fast-forward byte.</summary>
    bool FastForwardRequested { get; }
    /// <summary>CSuper::RunAnim(animation, 0, -1) (0x460C10), without the boss's sound-mask reset.</summary>
    void RunAnimation(int animation);
    /// <summary>Trig_GetPosition (0x4E3940): authored whole units shifted to Q12.</summary>
    FixedVector3 TriggerPosition(int node);
    /// <summary>Trig_GetLinksPointer (0x4E3880).</summary>
    IReadOnlyList<ushort> TriggerLinks(int node);
    /// <summary>Utils_GetGroundHeight (0x4E6840) with no support-body output.</summary>
    int GroundHeight(FixedVector3 position, int above, int below);
    /// <summary>Redbook_XAPlay (0x479EE0).</summary>
    void PlaySpeech(int bank, int slot, int priority);
}

/// <summary>The constructor-script interpreter of CDocOc (0x4347F0) and CSuperDocOck (0x4CC1F0, which adds move commands 2 and 5).</summary>
public static class OckCommandScript
{
    public static void Run(IOckCommandScriptState state, ReadOnlySpan<byte> script, IOckCommandHost host, bool superOck)
    {
        ArgumentNullException.ThrowIfNull(state);
        ArgumentNullException.ThrowIfNull(host);
        state.ScriptClock = unchecked(state.ScriptClock + host.ElapsedTicks);
        if (host.FastForwardRequested)
        {
            state.ScriptReading = 0;
            state.CommandBlocks.Clear();
            if (state.SkipNode != 0)
            {
                ActorBodyMotion body = host.Body;
                body.Position = host.TriggerPosition(state.SkipNode);
                IReadOnlyList<ushort> links = host.TriggerLinks(state.SkipNode);
                if (links.Count != 0)
                {
                    FixedVector3 target = host.TriggerPosition(links[0]) with { Y = body.Position.Y };
                    AimAngles aim = FixedAim.Calculate(body.Position, target);
                    body.Angles = new(aim.Pitch, aim.Yaw, 0);
                }
            }
        }

        while (state.ScriptReading != 0)
        {
            int time = Word(script, state.ScriptCursor);
            if (time != -1 && unchecked((uint)time) > unchecked((uint)state.ScriptClock)) break;
            state.ScriptClock = 0;
            int opcode = Word(script, state.ScriptCursor + 2);
            state.ScriptCursor += 4;
            switch (opcode)
            {
                case 1:
                {
                    FixedVector3 position = host.TriggerPosition(Operand(script, state));
                    int ground = host.GroundHeight(position, 0, 2048);
                    host.Body.Position = new(position.X, unchecked(ground - (state.Field21E << 12)), position.Z);
                    break;
                }
                case 2 when superOck:
                {
                    for (int index = 0; index < state.CommandBlocks.Count;)
                        if (state.CommandBlocks[index].Type == 6) state.CommandBlocks.RemoveAt(index);
                        else index++;
                    FixedVector3 target = host.TriggerPosition(Operand(script, state));
                    state.CommandBlocks.Add(new(2, target.X, target.Z));
                    state.ScriptReading = 0;
                    break;
                }
                case 4:
                {
                    int bank = Operand(script, state), slot = Operand(script, state), priority = Operand(script, state);
                    host.PlaySpeech(bank, slot, priority);
                    break;
                }
                case 5 when superOck:
                {
                    int node = Operand(script, state), speed = Operand(script, state);
                    FixedVector3 target = host.TriggerPosition(node);
                    state.CommandBlocks.Add(new(5, target.X, target.Y, target.Z, speed));
                    state.ScriptReading = 0;
                    break;
                }
                case 6:
                case 8:
                {
                    int value = Operand(script, state), ticks = Operand(script, state);
                    state.CommandBlocks.Add(new(opcode, value, unchecked(ticks + host.ElapsedTicks)));
                    break;
                }
                case 15:
                {
                    int animation = Operand(script, state);
                    state.CommandBlocks.Add(new(15));
                    state.ScriptReading = 0;
                    if (unchecked((ushort)host.AnimationId) != animation || host.AnimationFinished) host.RunAnimation(animation);
                    break;
                }
                case 16:
                    state.SkipNode = Operand(script, state);
                    break;
                case 255:
                    state.ScriptReading = 0;
                    break;
            }
        }

        for (int index = 0; index < state.CommandBlocks.Count;)
        {
            OckCommandBlock block = state.CommandBlocks[index];
            switch (block.Type)
            {
                case 2 when superOck:
                {
                    var target = new FixedVector3(block.Data[0], 0, block.Data[1]);
                    ActorBodyMotion body = host.Body;
                    if (XZDistance(target, body.Position) >= 64)
                    {
                        AimAngles aim = FixedAim.Calculate(body.Position with { Y = 0 }, target);
                        body.Velocity = FixedAim.Velocity(16, aim);
                        CinematicActorMotion.TurnTowards(body, aim, 8);
                        index++;
                    }
                    else
                    {
                        state.CommandBlocks.RemoveAt(index);
                        body.Velocity = default;
                        body.AngularVelocity = default;
                        body.AngularAcceleration = default;
                        state.ScriptReading = 1;
                    }
                    break;
                }
                case 5 when superOck:
                {
                    var target = new FixedVector3(block.Data[0], block.Data[1], block.Data[2]);
                    ActorBodyMotion body = host.Body;
                    if (FixedVectorMath.OriginalDistance(target, body.Position) < 64)
                    {
                        state.CommandBlocks.RemoveAt(index);
                        state.ScriptReading = 1;
                    }
                    else
                    {
                        body.Velocity = FixedVectorMath.Normalize((target - body.Position) >> 12) * block.Data[3];
                        index++;
                    }
                    break;
                }
                case 6:
                {
                    int remaining = unchecked(block.Data[1] - host.ElapsedTicks);
                    if (remaining < 0) state.CommandBlocks.RemoveAt(index);
                    else
                    {
                        block.Data[1] = remaining;
                        if (host.AnimationFinished || unchecked((ushort)host.AnimationId) != block.Data[0]) host.RunAnimation(block.Data[0]);
                        index++;
                    }
                    break;
                }
                case 8:
                {
                    int remaining = unchecked(block.Data[1] - host.ElapsedTicks);
                    if (remaining < 0)
                    {
                        state.CommandBlocks.RemoveAt(index);
                        state.Field4B0 = 0;
                    }
                    else
                    {
                        host.ItemFlags |= 4;
                        block.Data[1] = remaining;
                        state.Field4B0 = block.Data[0];
                        index++;
                    }
                    break;
                }
                case 15:
                    if ((host.PendingSignals & 1) != 0)
                    {
                        host.PendingSignals &= 0xFFFE;
                        state.CommandBlocks.RemoveAt(index);
                        state.ScriptReading = 1;
                    }
                    else
                    {
                        if (host.AnimationFinished) host.RunAnimation(unchecked((ushort)host.AnimationId));
                        index++;
                    }
                    break;
                default:
                    // The original reports "Bad command" and never advances past the block.
                    throw new InvalidDataException($"Ock command block type {block.Type} has no original handler.");
            }
        }

        if (state.CommandBlocks.Count == 0 && state.ScriptReading == 0) state.ScriptRunning = 0;
    }

    /// <summary>Utils_XZDist (0x4E61A0).</summary>
    public static int XZDistance(FixedVector3 first, FixedVector3 second)
    {
        int x = unchecked(first.X - second.X) >> 12, z = unchecked(first.Z - second.Z) >> 12;
        return FixedVectorMath.OriginalSquareRoot(unchecked(x * x + z * z));
    }

    private static int Operand(ReadOnlySpan<byte> script, IOckCommandScriptState state)
    {
        int value = Word(script, state.ScriptCursor);
        state.ScriptCursor += 2;
        return value;
    }

    private static int Word(ReadOnlySpan<byte> script, int offset)
    {
        if ((uint)offset > (uint)(script.Length - 2))
            throw new InvalidDataException("Ock command script runs past its authored constructor record.");
        return BinaryPrimitives.ReadInt16LittleEndian(script[offset..]);
    }
}
