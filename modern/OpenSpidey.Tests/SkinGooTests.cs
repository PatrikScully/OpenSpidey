using System.Text.Json;
using OpenSpidey.Core.Actors.Carnage;
using OpenSpidey.Core.Actors.SuperOck;
using OpenSpidey.Core.Actors.Venom;
using OpenSpidey.Core.Effects;
using OpenSpidey.Core.Mathematics;

internal static class SkinGooTests
{
    public static void Run(Action<bool, string> assert)
    {
        SkinGooParams parameters = SuperOckSkinGoo.Parameters;
        assert(SuperOckSkinGoo.Sources.Length == SkinGoo.SourceCount && parameters.StepBase == 0x3C && parameters.StepRange == 0x8C &&
            parameters.AmplitudeBase == 0x46 && parameters.AmplitudeRange == 0x64 && parameters.VelocityRange == 0x46 &&
            SuperOckSkinGoo.Sources.All(source => source.InitialFlip == 0) &&
            SuperOckSkinGoo.Sources[0].TextureA == "carnage_bit04_32" && SuperOckSkinGoo.Sources[18].Part == 1,
            "Super Ock electrified goo uses the 19 name sources at 0x557408 and params 60, 140, 70, 100, 70.");
        Replay(assert, SuperOckSkinGoo.Sources, parameters, "OpenSpidey.Tests.Fixtures.superock-skingoo.json", "Super Ock");

        SkinGooParams venomParameters = VenomSkinGoo.Parameters;
        assert(VenomSkinGoo.Sources.Length == SkinGoo.SourceCount && venomParameters == parameters &&
            VenomSkinGoo.Sources.All(source => source.InitialFlip == 0) &&
            VenomSkinGoo.Sources[0].Part == 16 && VenomSkinGoo.Sources[0].VertexA == 14 && VenomSkinGoo.Sources[0].VertexB == 15 &&
            VenomSkinGoo.Sources[0].TextureA == "venom_bit04_32" && VenomSkinGoo.Sources[0].TextureB == "venom_bit04_32" &&
            VenomSkinGoo.Sources[2].Part == 11 && VenomSkinGoo.Sources[7].VertexA == 17 && VenomSkinGoo.Sources[8].VertexA == 34 &&
            VenomSkinGoo.Sources[18].Part == 4 && VenomSkinGoo.Sources[18].VertexA == 7 && VenomSkinGoo.Sources[18].VertexB == 4 &&
            VenomSkinGoo.Sources[18].TextureA == "venom_bit01_32" && VenomSkinGoo.Sources[18].TextureB == "venom_bit03_32",
            "Venom electrified goo uses the 19 name sources at 0x559E98 and the same params at 0x55A3A8.");
        Replay(assert, VenomSkinGoo.Sources, venomParameters, "OpenSpidey.Tests.Fixtures.venom-skingoo.json", "Venom");

        SkinGooParams carnageParameters = CarnageSkinGoo.Parameters;
        assert(CarnageSkinGoo.Sources.Length == SkinGoo.SourceCount && carnageParameters == venomParameters &&
            CarnageSkinGoo.Sources.All(source => source.InitialFlip == 0) &&
            CarnageSkinGoo.TextureName(CarnageSkinGoo.Bit04) == "carnage_bit04_32" &&
            CarnageSkinGoo.TextureName(CarnageSkinGoo.Bit03) == "carnage_bit03_32" &&
            CarnageSkinGoo.TextureName(CarnageSkinGoo.Bit01) == "carnage_bit01_32" &&
            CarnageSkinGoo.Sources[0].Part == 10 && CarnageSkinGoo.Sources[0].VertexA == 14 && CarnageSkinGoo.Sources[0].VertexB == 15 &&
            CarnageSkinGoo.Sources[0].TextureA == "carnage_bit04_32" && CarnageSkinGoo.Sources[0].TextureB == "carnage_bit04_32" &&
            CarnageSkinGoo.Sources[2].Part == 13 && CarnageSkinGoo.Sources[2].VertexA == 0 && CarnageSkinGoo.Sources[2].VertexB == 10 &&
            CarnageSkinGoo.Sources[2].TextureA == "carnage_bit03_32" && CarnageSkinGoo.Sources[2].TextureB == "carnage_bit01_32" &&
            CarnageSkinGoo.Sources[6].Part == 12 && CarnageSkinGoo.Sources[6].VertexA == 28 && CarnageSkinGoo.Sources[6].VertexB == 19 &&
            CarnageSkinGoo.Sources[7].Part == 8 && CarnageSkinGoo.Sources[7].VertexA == 17 &&
            CarnageSkinGoo.Sources[12].Part == 17 && CarnageSkinGoo.Sources[18].Part == 1 &&
            CarnageSkinGoo.Sources[18].VertexA == 7 && CarnageSkinGoo.Sources[18].VertexB == 4,
            "Carnage electrified goo uses the 19 checksum sources at 0x548CC8 and params 60, 140, 70, 100, 70.");
        Replay(assert, CarnageSkinGoo.Sources, carnageParameters, "OpenSpidey.Tests.Fixtures.carnage-skingoo.json", "Carnage",
            spawn => CarnageSkinGoo.TextureName(spawn.GetProperty("checksum").GetUInt32()));

        SkinGooEmitter emitter = new(SuperOckSkinGoo.Sources, parameters);
        int[] script = [0, 0, 0, 0, 0, 70, 70, 70];
        for (int tick = 0; tick < 3; tick++)
        {
            int used = 0;
            emitter.Tick(_ => script[used++], Vertex, default, false, 0, _ => (default, default));
        }
        assert(emitter.Particles.Count == 3 && emitter.Particles[0].AccumulatorA == 180 && emitter.Particles[2].AccumulatorA == 60 &&
            emitter.Particles.All(particle => particle.Alive && particle.CodeBgr == 0x1C0281 && particle.Tint == 0x808080),
            "The electrified bit spawns one opaque grey CSkinGoo per tick and moves it on that same tick.");

        SkinGooEmitter venom = new(VenomSkinGoo.Sources, venomParameters);
        int venomRolls = 0;
        venom.Tick(_ => script[venomRolls++], Vertex, default, false, 0, _ => (new(100, 0, 0), new(0, 0, 100)));
        SkinGooParticle born = venom.Particles[0];
        int step = born.StepA;
        int before = born.AccumulatorA;
        venom.Spawning = false;
        venomRolls = 0;
        venom.Tick(_ => script[venomRolls++], Vertex, default, false, 0, _ => (new(100, 0, 0), new(0, 0, 100)));
        assert(venom.Particles.Count == 1 && venomRolls == 0 && born.Part == 16 && born.Texture == "venom_bit04_32" &&
            born.Alive && born.AccumulatorA == before + step,
            "Deleting CVenomElectrified stops new quads; the one already born keeps moving.");

        SkinGooEmitter carnage = new(CarnageSkinGoo.Sources, carnageParameters);
        int carnageRolls = 0;
        carnage.Tick(_ => script[carnageRolls++], Vertex, default, false, 0, _ => (new(100, 0, 0), new(0, 0, 100)));
        SkinGooParticle carnageBorn = carnage.Particles[0];
        int carnageStep = carnageBorn.StepA;
        int carnageBefore = carnageBorn.AccumulatorA;
        carnage.Spawning = false;
        carnageRolls = 0;
        carnage.Tick(_ => script[carnageRolls++], Vertex, default, false, 0, _ => (new(100, 0, 0), new(0, 0, 100)));
        assert(carnage.Particles.Count == 1 && carnageRolls == 0 && carnageBorn.Part == 10 && carnageBorn.Texture == "carnage_bit04_32" &&
            carnageBorn.Alive && carnageBorn.AccumulatorA == carnageBefore + carnageStep,
            "Deleting CCarnageElectrified stops new quads; the one already born keeps moving.");
    }

    private static void Replay(Action<bool, string> assert, IReadOnlyList<SkinGooSource> sources, SkinGooParams parameters,
        string fixture, string label, Func<JsonElement, string>? texture = null)
    {
        using Stream stream = typeof(SkinGooTests).Assembly.GetManifestResourceStream(fixture)!;
        using JsonDocument document = JsonDocument.Parse(stream);
        int caseIndex = 0;
        foreach (JsonElement test in document.RootElement.EnumerateArray())
        {
            byte[] flips = sources.Select(source => source.InitialFlip).ToArray();
            int spawnIndex = 0;
            foreach (JsonElement spawn in test.GetProperty("spawns").EnumerateArray())
            {
                int[] rolls = spawn.GetProperty("rolls").EnumerateArray().Select(value => value.GetInt32()).ToArray();
                JsonElement first = spawn.GetProperty("frames")[0];
                int cursor = 0;
                SkinGooParticle particle = SkinGoo.Create(sources.ToArray(), flips, parameters, _ => rolls[cursor++], Vertex,
                    (first[0].GetInt32() & 0x800) != 0, (byte)first[1].GetInt32());
                JsonElement local = spawn.GetProperty("local");
                JsonElement step = spawn.GetProperty("step");
                JsonElement velocity = spawn.GetProperty("vel");
                string? mismatch = null;
                void Fail(string detail) => mismatch ??= detail;
                if (cursor != spawn.GetProperty("rollsUsed").GetInt32()) Fail($"rolls {cursor}");
                if (particle.Part != spawn.GetProperty("part").GetInt32()) Fail($"part {particle.Part}");
                if (particle.LocalA.X != local[0].GetInt32() || particle.LocalA.Y != local[1].GetInt32() || particle.LocalA.Z != local[2].GetInt32() ||
                    particle.LocalB.X != local[3].GetInt32() || particle.LocalB.Y != local[4].GetInt32() || particle.LocalB.Z != local[5].GetInt32())
                    Fail($"local {particle.LocalA}/{particle.LocalB}");
                string expectedTexture = texture?.Invoke(spawn) ?? spawn.GetProperty("texture").GetString()!;
                if (particle.Texture != expectedTexture) Fail($"texture {particle.Texture}");
                if (particle.StepA != step[0].GetInt32() || particle.StepB != step[1].GetInt32() || particle.Amplitude != spawn.GetProperty("amp").GetInt32())
                    Fail($"step {particle.StepA},{particle.StepB} amp {particle.Amplitude}");
                if (particle.Velocity.X != velocity[0].GetInt32() || particle.Velocity.Y != velocity[1].GetInt32() || particle.Velocity.Z != velocity[2].GetInt32())
                    Fail($"vel {particle.Velocity}");
                if (particle.CodeBgr != spawn.GetProperty("code").GetUInt32() || particle.Tint != spawn.GetProperty("tint").GetUInt32())
                    Fail($"code {particle.CodeBgr:X} tint {particle.Tint:X}");
                int frameIndex = 0;
                foreach (JsonElement frame in spawn.GetProperty("frames").EnumerateArray())
                {
                    if (particle.Alive)
                        SkinGoo.Advance(particle, Vector(frame, 5), Vector(frame, 8), Vector(frame, 2),
                            (frame[0].GetInt32() & 0x800) != 0, (byte)frame[1].GetInt32());
                    JsonElement motion = spawn.GetProperty("motion")[frameIndex];
                    JsonElement accumulator = motion.GetProperty("acc");
                    JsonElement corners = motion.GetProperty("corners");
                    if (particle.AccumulatorA != accumulator[0].GetInt32() || particle.AccumulatorB != accumulator[1].GetInt32() ||
                        particle.Age != motion.GetProperty("age").GetInt32() || particle.Alive != (motion.GetProperty("alive").GetInt32() != 0) ||
                        particle.CodeBgr != motion.GetProperty("code").GetUInt32() || particle.Tint != motion.GetProperty("tint").GetUInt32() ||
                        !Same(particle.Position, corners[0]) || !Same(particle.PositionB, corners[1]) ||
                        !Same(particle.PositionC, corners[2]) || !Same(particle.PositionD, corners[3]))
                        Fail($"frame {frameIndex} acc {particle.AccumulatorA},{particle.AccumulatorB} age {particle.Age} alive {particle.Alive} " +
                            $"code {particle.CodeBgr:X} tint {particle.Tint:X} pos {particle.Position} {particle.PositionB} {particle.PositionC} {particle.PositionD}");
                    frameIndex++;
                }
                assert(mismatch is null, $"Actual PC {label} SkinGoo case {caseIndex} spawn {spawnIndex}: {mismatch ?? "source, launch and every flared quad."}");
                spawnIndex++;
            }
            caseIndex++;
        }
    }

    private static SkinGooVertex Vertex(int part, int index) =>
        new((short)(part * 3 + index), (short)(index * 5 - 20), (short)(100 - part));

    private static FixedVector3 Vector(JsonElement frame, int offset) =>
        new(frame[offset].GetInt32(), frame[offset + 1].GetInt32(), frame[offset + 2].GetInt32());

    private static bool Same(FixedVector3 value, JsonElement row) =>
        value.X == row[0].GetInt32() && value.Y == row[1].GetInt32() && value.Z == row[2].GetInt32();
}
