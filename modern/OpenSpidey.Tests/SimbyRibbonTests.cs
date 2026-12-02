using System.Text.Json;
using OpenSpidey.Core.Effects;
using OpenSpidey.Core.Mathematics;

internal static class SimbyRibbonTests
{
    public static void Run(Action<bool, string> assert)
    {
        using Stream stream = typeof(SimbyRibbonTests).Assembly.GetManifestResourceStream("OpenSpidey.Tests.Fixtures.simby-ribbon.json")
            ?? throw new InvalidOperationException("Missing the CSimpleTexturedRibbon fixture.");
        using JsonDocument document = JsonDocument.Parse(stream);
        int cases = 0, checks = 0;
        foreach (JsonElement test in document.RootElement.GetProperty("cases").EnumerateArray())
        {
            var ribbons = new List<SimpleTexturedRibbon>();
            SimpleTexturedRibbon? head = null;
            JsonElement expected = test.GetProperty("checks");
            int check = 0;
            foreach (JsonElement step in test.GetProperty("steps").EnumerateArray())
            {
                if (step[0].GetString() == "check")
                {
                    string? mismatch = Difference(head, ribbons, expected[check]);
                    assert(mismatch is null, mismatch ?? $"Case {cases} check {check} matches CSimpleTexturedRibbon.");
                    check++;
                    checks++;
                    continue;
                }
                Apply(step, ribbons, ref head);
            }
            if (check != expected.GetArrayLength())
                throw new InvalidOperationException($"Case {cases} left ribbon checks unread.");
            cases++;
        }
        assert(cases == 8 && checks == 17, "The ribbon oracle covers construction, slink, climb and the display list.");
        SimpleTexturedRibbon? rejected = null;
        assert(Throws(() => new SimpleTexturedRibbon(0, ref rejected)), "CSimpleTexturedRibbon rejects zero faces.");
        var sample = new SimpleTexturedRibbon(1, ref rejected);
        assert(Throws(() => sample.SetWidthAt(sample.FaceCount + 1, 1)), "SetWidthi rejects an index past the extra spine point.");
    }

    private static bool Throws(Action action)
    {
        try { action(); return false; }
        catch (InvalidOperationException) { return true; }
    }

    private static void Apply(JsonElement step, List<SimpleTexturedRibbon> ribbons, ref SimpleTexturedRibbon? head)
    {
        string op = step[0].GetString() ?? "";
        int Arg(int index) => checked((int)step[index].GetInt64());
        SimpleTexturedRibbon Ribbon(int id) => ribbons[id];
        switch (op)
        {
            case "new":
                ribbons.Add(new SimpleTexturedRibbon(Arg(1), ref head));
                break;
            case "protect":
                Ribbon(Arg(1)).Protected = true;
                break;
            case "texture":
                Ribbon(Arg(1)).SetTexture(new(
                    unchecked((byte)Arg(2)), unchecked((byte)Arg(3)), unchecked((ushort)Arg(4)),
                    unchecked((byte)Arg(5)), unchecked((byte)Arg(6)), unchecked((ushort)Arg(7)),
                    unchecked((byte)Arg(8)), unchecked((byte)Arg(9)), unchecked((byte)Arg(10)),
                    unchecked((byte)Arg(11)), unchecked((uint)step[12].GetInt64())));
                break;
            case "opaque": Ribbon(Arg(1)).SetOpaque(); break;
            case "rgb": Ribbon(Arg(1)).SetRgb(unchecked((byte)Arg(2)), unchecked((byte)Arg(3)), unchecked((byte)Arg(4))); break;
            case "width": Ribbon(Arg(1)).SetWidth(Arg(2)); break;
            case "widthi": Ribbon(Arg(1)).SetWidthAt(Arg(2), Arg(3)); break;
            case "point": Ribbon(Arg(1)).SetPoint(Arg(2), new(Arg(3), Arg(4), Arg(5))); break;
            case "pointy": Ribbon(Arg(1)).SetPointY(Arg(2), Arg(3)); break;
            case "delete": Ribbon(Arg(1)).Delete(ref head); break;
            default: throw new InvalidOperationException($"Unknown ribbon step {op}.");
        }
    }

    private static string? Difference(SimpleTexturedRibbon? head, List<SimpleTexturedRibbon> ribbons, JsonElement expected)
    {
        int headIndex = head is null ? -1 : ribbons.IndexOf(head);
        if (headIndex != expected.GetProperty("head").GetInt32()) return $"head {headIndex}";
        int alive = 0;
        foreach (SimpleTexturedRibbon ribbon in ribbons) if (ribbon.Alive) alive++;
        if (alive != expected.GetProperty("bits").GetInt32()) return $"display count {alive}";
        JsonElement list = expected.GetProperty("ribbons");
        if (list.GetArrayLength() != ribbons.Count) return "ribbon count";
        for (int i = 0; i < ribbons.Count; i++)
        {
            SimpleTexturedRibbon ribbon = ribbons[i];
            JsonElement item = list[i];
            bool living = item.GetProperty("alive").GetInt32() != 0;
            if (ribbon.Alive != living) return $"ribbon {i} alive";
            if (!living) continue;
            if (ribbon.FaceCount != item.GetProperty("faces").GetInt32() || ribbon.FacesToDisplay != item.GetProperty("display").GetInt32())
                return $"ribbon {i} faces";
            if (ribbon.Protected != (item.GetProperty("protected").GetInt32() != 0)) return $"ribbon {i} protected";
            JsonElement friction = item.GetProperty("friction");
            if (ribbon.FrictionX != friction[0].GetInt32() || ribbon.FrictionY != friction[1].GetInt32() || ribbon.FrictionZ != friction[2].GetInt32())
                return $"ribbon {i} friction";
            int prev = ribbon.Previous is null ? -1 : ribbons.IndexOf(ribbon.Previous);
            int next = ribbon.Next is null ? -1 : ribbons.IndexOf(ribbon.Next);
            if (prev != item.GetProperty("prev").GetInt32() || next != item.GetProperty("next").GetInt32()) return $"ribbon {i} links";
            JsonElement faces = item.GetProperty("faces_data");
            if (faces.GetArrayLength() != ribbon.Faces.Length) return $"ribbon {i} face records";
            for (int face = 0; face < ribbon.Faces.Length; face++)
            {
                SimpleRibbonFace record = ribbon.Faces[face];
                JsonElement data = faces[face];
                if (record.Code != data.GetProperty("code").GetInt32() || record.Param != data.GetProperty("param").GetInt32())
                    return $"ribbon {i} face {face} code";
                JsonElement corners = data.GetProperty("corners");
                byte[] actual = [record.Vertex0, record.Vertex1, record.Vertex2, record.Vertex3, record.Cross0, record.Cross1, record.Cross2, record.Cross3];
                for (int corner = 0; corner < actual.Length; corner++)
                    if (actual[corner] != corners[corner].GetInt32()) return $"ribbon {i} face {face} corners";
                JsonElement pad = data.GetProperty("pad");
                if (record.Pad0 != pad[0].GetInt32() || record.Pad1 != pad[1].GetInt32()) return $"ribbon {i} face {face} pad";
                JsonElement uv = data.GetProperty("uv");
                long[] page = [record.U0, record.V0, record.Clut, record.U1, record.V1, record.Page, record.U2, record.V2, record.U3, record.V3, record.TexWindow];
                for (int channel = 0; channel < page.Length; channel++)
                    if (page[channel] != uv[channel].GetInt64()) return $"ribbon {i} face {face} texture";
            }
            if (!Same(ribbon.Colours, item.GetProperty("colours"))) return $"ribbon {i} colours";
            if (!Same(ribbon.Widths, item.GetProperty("widths"))) return $"ribbon {i} widths";
            JsonElement points = item.GetProperty("points");
            if (points.GetArrayLength() != ribbon.Points.Length) return $"ribbon {i} points";
            for (int point = 0; point < ribbon.Points.Length; point++)
            {
                FixedVector3 position = ribbon.Points[point];
                JsonElement expectedPoint = points[point];
                if (position.X != expectedPoint[0].GetInt32() || position.Y != expectedPoint[1].GetInt32() || position.Z != expectedPoint[2].GetInt32())
                    return $"ribbon {i} point {point}";
            }
        }
        return null;
    }

    private static bool Same(uint[] actual, JsonElement expected)
    {
        if (expected.GetArrayLength() != actual.Length) return false;
        for (int i = 0; i < actual.Length; i++) if (actual[i] != expected[i].GetUInt32()) return false;
        return true;
    }
}
