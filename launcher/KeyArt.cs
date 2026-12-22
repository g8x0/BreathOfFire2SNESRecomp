using System.Drawing;
using System.Drawing.Drawing2D;
using System.Drawing.Imaging;
using System.Security.Cryptography;
using Companion.Launcher.Core;

/// <summary>
/// The launcher's own look: its colours, the Play page's picture and the app icon, all drawn here in code. Nothing is
/// taken from the game. The picture is dawn over Gate, Ryu's hometown: the green ridge behind the houses is a dragon
/// asleep, the pines along its back are its spines, and the church's round window holds the shamans' four elements.
/// </summary>
public static class KeyArt
{
    /// <summary>Raise it when the picture changes, so an older one in the data folder is drawn again.</summary>
    private const int Version = 1;

    // Lake slate, dragon jade, window gold.
    public const string Background = "#132730", Surface = "#1F3944", Accent = "#93D3AC", Text = "#EDF5F2", Muted = "#AFC6C8", Rule = "#EBC368", Title = "#DDF1E6";

    public static string PicturePath(string dataRoot) => Path.Combine(dataRoot, GameAdapter.GameId, "art", $"gate-{Version}.png");

    public static LauncherTheme Theme(string dataRoot) => new(Background, Surface, Accent, Text, Muted)
    {
        HeroImage = EnsurePicture(dataRoot),
        Kicker = "Super Nintendo · Recompiled",
        TitleColor = Title,
        RuleColor = Rule,
        DisplayFont = DisplayFont(),
    };

    /// <summary>Constantia Bold, which comes with Windows; without it the launcher uses its normal typeface.</summary>
    private static string? DisplayFont()
    {
        var path = Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.Fonts), "constanb.ttf");
        return File.Exists(path) ? path : null;
    }

    /// <summary>The picture's path, drawing it the first time. Null when it cannot be written; the page then shows its plain glow.</summary>
    public static string? EnsurePicture(string dataRoot)
    {
        var path = PicturePath(dataRoot);
        if (File.Exists(path)) return path;
        var part = path + "." + Convert.ToHexString(RandomNumberGenerator.GetBytes(4)) + ".part";
        try
        {
            Directory.CreateDirectory(Path.GetDirectoryName(path)!);
            using (var picture = DrawPicture()) picture.Save(part, ImageFormat.Png);
            File.Move(part, path, overwrite: true);
            return path;
        }
        catch (Exception error) when (error is IOException or UnauthorizedAccessException or System.Runtime.InteropServices.ExternalException)
        {
            try { File.Delete(part); } catch (Exception e) when (e is IOException or UnauthorizedAccessException) { }
            return File.Exists(path) ? path : null;
        }
    }

    private static Color C(string hex, int alpha = 255) => Color.FromArgb(alpha, ColorTranslator.FromHtml(hex));
    private static PointF P(float x, float y) => new(x, y);

    private static Graphics Canvas(Bitmap bitmap)
    {
        var g = Graphics.FromImage(bitmap);
        g.SmoothingMode = SmoothingMode.AntiAlias;
        g.PixelOffsetMode = PixelOffsetMode.HighQuality;
        return g;
    }

    // ---------------------------------------------------------------- the picture

    private const int Width = 1800, Height = 1000;

    public static Bitmap DrawPicture()
    {
        var bitmap = new Bitmap(Width, Height, PixelFormat.Format24bppRgb);
        using var g = Canvas(bitmap);
        Sky(g);
        Dragon(g);
        Mist(g, 660, 90, C("#CFE3D2", 120));
        Village(g);
        return bitmap;
    }

    private static void Sky(Graphics g)
    {
        using (var sky = new LinearGradientBrush(new Rectangle(0, 0, Width, 680), Color.Black, Color.Black, LinearGradientMode.Vertical))
        {
            sky.InterpolationColors = new ColorBlend
            {
                Colors = new[] { C("#1D4656"), C("#3C7A86"), C("#8DB9A9"), C("#F0D9A6"), C("#F4C48E") },
                Positions = new[] { 0f, .3f, .6f, .86f, 1f },
            };
            g.FillRectangle(sky, 0, 0, Width, 680);
        }
        Glow(g, 900, 330, 520, C("#FFF1C4", 190));
        using (var sun = new SolidBrush(C("#FFF3CE"))) g.FillEllipse(sun, 900 - 74, 330 - 74, 148, 148);
        // Long flat clouds, lit from below.
        foreach (var (x, y, w, h, a) in new[] { (1180f, 150f, 520f, 20f, 110), (1330f, 182f, 330f, 14f, 90), (560f, 214f, 380f, 16f, 90), (1010f, 262f, 300f, 11f, 80), (1500f, 250f, 260f, 12f, 70) })
            using (var cloud = new SolidBrush(C("#F6E3BE", a))) g.FillEllipse(cloud, x, y, w, h);
        // Two far ranges.
        Fill(g, C("#79A9A3"), 0, P(0, 520), P(220, 440), P(420, 500), P(660, 410), P(860, 500), P(1080, 430), P(1300, 500), P(1560, 380), P(1800, 470), P(1800, 760), P(0, 760));
        Fill(g, C("#5B918F"), 0, P(0, 600), P(260, 520), P(520, 590), P(760, 520), P(1100, 580), P(1500, 500), P(1800, 560), P(1800, 760), P(0, 760));
    }

    /// <summary>The ridge: tail to the left, back in the middle, head resting on its forepaws at the right.</summary>
    private static void Dragon(Graphics g)
    {
        PointF[] back =
        {
            P(420, 700), P(560, 664), P(700, 590), P(820, 486), P(940, 392), P(1070, 352), P(1200, 372), P(1300, 440), P(1372, 512), P(1440, 536),
        };
        using var body = new GraphicsPath();
        body.AddCurve(back, .5f);
        body.AddLine(P(1440, 536), P(1520, 760));
        body.AddLine(P(1520, 760), P(420, 760));
        body.CloseFigure();

        // Pines along the back, tallest at the top: the spines.
        using (var line = new GraphicsPath())
        {
            line.AddCurve(back, .5f);
            line.Flatten(null, .5f);
            var points = line.PathPoints;
            float walked = 0, next = 70;
            for (var i = 1; i < points.Length; i++)
            {
                walked += Distance(points[i - 1], points[i]);
                if (walked < next) continue;
                var middle = 1 - Math.Abs(points[i].X - 1060) / 640;
                var height = 26 + 74 * Math.Max(0, middle);
                Pine(g, points[i].X, points[i].Y + 10, height, C("#234F4A"), lean: (points[i].X - 1060) * .02f);
                next = walked + 24 + 16 * Math.Max(0, middle);
            }
        }

        using (var fill = new LinearGradientBrush(new Rectangle(400, 340, 1200, 430), C("#7DBB8B"), C("#23524E"), LinearGradientMode.Vertical)) g.FillPath(fill, body);

        // Folded wing and haunch, as folds of the hill.
        var clip = g.Save();
        g.SetClip(body);
        Fill(g, C("#3F7F69", 210), .5f, P(880, 520), P(960, 440), P(1080, 408), P(1200, 452), P(1262, 540), P(1190, 520), P(1140, 566), P(1070, 530), P(1010, 584), P(950, 540));
        using (var fold = new Pen(C("#A9DBAA", 170), 5)) g.DrawCurve(fold, new[] { P(880, 520), P(960, 440), P(1080, 408), P(1200, 452), P(1262, 540) }, .5f);
        foreach (var x in new[] { 1000f, 1080f, 1150f })
            using (var rib = new Pen(C("#A9DBAA", 90), 3)) g.DrawCurve(rib, new[] { P(1080, 410), P((1080 + x) / 2 + 6, 470), P(x - 6, 545) }, .5f);
        Fill(g, C("#2F6A5C", 170), .5f, P(640, 760), P(660, 660), P(740, 600), P(830, 620), P(880, 700), P(880, 760));
        g.Restore(clip);
        using (var rim = new Pen(C("#D9F0B9", 200), 5)) g.DrawCurve(rim, back, .5f);

        // Forepaw under the chin.
        Fill(g, C("#2C6458"), .4f, P(1330, 730), P(1380, 672), P(1500, 652), P(1640, 664), P(1700, 690), P(1700, 740));
        // Horns, swept back.
        Fill(g, C("#F0E2B6"), .45f, P(1452, 520), P(1402, 462), P(1330, 432), P(1262, 430), P(1338, 470), P(1392, 520), P(1430, 552));
        Fill(g, C("#D5C391"), .45f, P(1496, 512), P(1464, 446), P(1404, 404), P(1346, 392), P(1408, 440), P(1444, 500), P(1470, 536));
        // Head: brow, long muzzle, jaw.
        PointF[] head =
        {
            P(1400, 560), P(1440, 518), P(1500, 502), P(1556, 520), P(1604, 560), P(1668, 580), P(1722, 604), P(1736, 640), P(1706, 668), P(1610, 680), P(1510, 690), P(1430, 672), P(1392, 620),
        };
        using (var skull = new GraphicsPath())
        {
            skull.AddClosedCurve(head, .45f);
            using var fill = new LinearGradientBrush(new Rectangle(1380, 490, 370, 210), C("#93CB93"), C("#357263"), LinearGradientMode.Vertical);
            g.FillPath(fill, skull);
        }
        using (var rim = new Pen(C("#E2F4C2", 210), 5)) g.DrawCurve(rim, head[1..8], .45f);
        // Ear fin.
        Fill(g, C("#3F7F69"), .4f, P(1440, 584), P(1396, 560), P(1340, 566), P(1376, 592), P(1350, 622), P(1400, 622), P(1446, 634));
        // The closed eye, mouth and nostril.
        using (var lid = new Pen(C("#17382F"), 8) { StartCap = LineCap.Round, EndCap = LineCap.Round })
        {
            g.DrawCurve(lid, new[] { P(1520, 574), P(1545, 592), P(1576, 594), P(1602, 582) }, .5f);
            lid.Width = 5;
            g.DrawCurve(lid, new[] { P(1540, 652), P(1610, 648), P(1680, 640), P(1728, 636) }, .5f);
        }
        using (var nostril = new SolidBrush(C("#17382F"))) g.FillEllipse(nostril, 1690, 602, 15, 9);
        using (var brow = new Pen(C("#D9F0B9", 190), 6) { StartCap = LineCap.Round, EndCap = LineCap.Round }) g.DrawCurve(brow, new[] { P(1506, 550), P(1546, 546), P(1590, 562) }, .5f);
    }

    private static void Village(Graphics g)
    {
        // The meadow, and the lane to the gate.
        Fill(g, C("#2B5F55"), .4f, P(0, 740), P(300, 706), P(700, 716), P(1060, 690), P(1420, 712), P(1800, 690), P(1800, 1000), P(0, 1000));
        Fill(g, C("#1C453F"), .4f, P(0, 830), P(420, 790), P(900, 812), P(1360, 780), P(1800, 806), P(1800, 1000), P(0, 1000));
        Fill(g, C("#C9B583", 210), .3f, P(1150, 1000), P(1190, 880), P(1160, 800), P(1196, 742), P(1216, 742), P(1206, 800), P(1262, 880), P(1290, 1000));

        House(g, 770, 724, 96, 50, 46);
        House(g, 890, 742, 108, 54, 52);
        House(g, 1300, 742, 104, 54, 50);
        House(g, 1424, 730, 92, 48, 44);
        House(g, 1548, 750, 116, 56, 54);
        Church(g, 1052, 748);
        Gate(g, 1206, 764);
        foreach (var (x, y, h) in new[] { (720f, 742f, 84f), (1000f, 764f, 62f), (1392f, 764f, 70f), (1524f, 764f, 58f), (1690f, 756f, 104f), (1736f, 770f, 78f), (640f, 760f, 96f) })
            Pine(g, x, y, h, C("#12322F"), 0);
    }

    private static void House(Graphics g, float x, float ground, float w, float wall, float roof)
    {
        using (var walls = new SolidBrush(C("#D8C6A0"))) g.FillRectangle(walls, x, ground - wall, w, wall);
        using (var shade = new SolidBrush(C("#A48E6E"))) g.FillRectangle(shade, x, ground - wall, w * .3f, wall);
        Fill(g, C("#8C4A46"), 0, P(x - 12, ground - wall + 4), P(x + w * .24f, ground - wall - roof), P(x + w * .86f, ground - wall - roof), P(x + w + 12, ground - wall + 4));
        Fill(g, C("#6D3A3D"), 0, P(x - 12, ground - wall + 4), P(x + w * .24f, ground - wall - roof), P(x + w * .36f, ground - wall + 4));
        using var light = new SolidBrush(C("#FFDC83"));
        g.FillRectangle(light, x + w * .44f, ground - wall * .68f, 13, 16);
        g.FillRectangle(light, x + w * .72f, ground - wall * .68f, 13, 16);
    }

    /// <summary>The church of St. Eva: a tall gable, a spire, and the round window with fire, water, wind and earth.</summary>
    private static void Church(Graphics g, float x, float ground)
    {
        Fill(g, C("#4A5E78"), 0, P(x - 22, ground - 196), P(x, ground - 286), P(x + 22, ground - 196));
        using (var tower = new SolidBrush(C("#C9C5B4"))) g.FillRectangle(tower, x - 18, ground - 200, 36, 70);
        Fill(g, C("#E9E3CF"), 0, P(x - 56, ground), P(x - 56, ground - 96), P(x, ground - 170), P(x + 56, ground - 96), P(x + 56, ground));
        Fill(g, C("#B9B6A8"), 0, P(x - 56, ground), P(x - 56, ground - 96), P(x - 30, ground - 130), P(x - 30, ground));
        using (var roof = new Pen(C("#4A5E78"), 13) { LineJoin = LineJoin.Miter }) g.DrawLines(roof, new[] { P(x - 68, ground - 84), P(x, ground - 174), P(x + 68, ground - 84) });
        Glow(g, x, ground - 92, 60, C("#FFE7A6", 130));
        RoundWindow(g, x, ground - 92, 27);
        using var door = new GraphicsPath();
        door.AddArc(x - 14, ground - 46, 28, 28, 180, 180);
        door.AddLine(x + 14, ground, x - 14, ground);
        door.CloseFigure();
        using var wood = new SolidBrush(C("#5B3B34"));
        g.FillPath(wood, door);
    }

    private static readonly string[] Elements = { "#E9694F", "#4F9FE0", "#C9E36E", "#D79A45" };   // fire, water, wind, earth

    private static void RoundWindow(Graphics g, float x, float y, float r)
    {
        for (var i = 0; i < 4; i++)
            using (var glass = new SolidBrush(C(Elements[i]))) g.FillPie(glass, x - r, y - r, r * 2, r * 2, i * 90 - 90, 90);
        using var lead = new Pen(C("#2A3444"), Math.Max(2, r * .15f));
        g.DrawEllipse(lead, x - r, y - r, r * 2, r * 2);
        g.DrawLine(lead, x - r, y, x + r, y);
        g.DrawLine(lead, x, y - r, x, y + r);
        using var heart = new SolidBrush(C("#FFF3CE"));
        g.FillEllipse(heart, x - r * .26f, y - r * .26f, r * .52f, r * .52f);
    }

    /// <summary>The village gate: two posts and a lintel over the lane.</summary>
    private static void Gate(Graphics g, float x, float ground)
    {
        using var post = new SolidBrush(C("#6C4B3A"));
        using var lit = new SolidBrush(C("#93694B"));
        foreach (var side in new[] { -34f, 24f })
        {
            g.FillRectangle(post, x + side, ground - 82, 11, 84);
            g.FillRectangle(lit, x + side + 7, ground - 82, 4, 84);
        }
        Fill(g, C("#7C5540"), 0, P(x - 52, ground - 80), P(x - 40, ground - 96), P(x + 41, ground - 96), P(x + 53, ground - 80));
        using var rail = new Pen(C("#6C4B3A"), 5);
        foreach (var y in new[] { -34f, -16f })
        {
            g.DrawLine(rail, x - 92, ground + y + 3, x - 34, ground + y);
            g.DrawLine(rail, x + 34, ground + y, x + 96, ground + y + 4);
        }
        foreach (var dx in new[] { -90f, -62f, 66f, 94f }) g.DrawLine(rail, x + dx, ground - 40, x + dx, ground + 8);
    }

    private static void Pine(Graphics g, float x, float ground, float height, Color color, float lean)
    {
        using var brush = new SolidBrush(color);
        for (var tier = 0; tier < 3; tier++)
        {
            var bottom = ground - height * .26f * tier;
            var half = height * (.25f - .06f * tier);
            g.FillPolygon(brush, new[] { P(x - half, bottom), P(x + lean * (tier + 1) / 3, bottom - height * .5f), P(x + half, bottom) });
        }
    }

    private static void Mist(Graphics g, float y, float height, Color color)
    {
        var box = new RectangleF(0, y - height / 2, Width, height);
        using var brush = new LinearGradientBrush(new RectangleF(box.X, box.Y - 1, box.Width, box.Height + 2), Color.FromArgb(0, color), Color.FromArgb(0, color), LinearGradientMode.Vertical);
        brush.InterpolationColors = new ColorBlend { Colors = new[] { Color.FromArgb(0, color), color, Color.FromArgb(0, color) }, Positions = new[] { 0f, .6f, 1f } };
        g.FillRectangle(brush, box);
    }

    private static void Glow(Graphics g, float x, float y, float r, Color color)
    {
        using var path = new GraphicsPath();
        path.AddEllipse(x - r, y - r, r * 2, r * 2);
        using var brush = new PathGradientBrush(path) { CenterColor = color, SurroundColors = new[] { Color.FromArgb(0, color) } };
        brush.SetSigmaBellShape(1f);
        g.FillPath(brush, path);
    }

    private static void Fill(Graphics g, Color color, float tension, params PointF[] points)
    {
        using var brush = new SolidBrush(color);
        if (tension == 0) g.FillPolygon(brush, points);
        else g.FillClosedCurve(brush, points, FillMode.Winding, tension);
    }

    private static float Distance(PointF a, PointF b) => MathF.Sqrt((a.X - b.X) * (a.X - b.X) + (a.Y - b.Y) * (a.Y - b.Y));

    // ---------------------------------------------------------------- the icon

    /// <summary>The icon: the dragon curled asleep around the church's window.</summary>
    public static Bitmap DrawIcon(int size)
    {
        // Drawn at 1024 and reduced in halves, so the small sizes stay clean.
        var big = new Bitmap(1024, 1024, PixelFormat.Format32bppArgb);
        using (var g = Canvas(big))
        {
            using (var tile = new GraphicsPath())
            {
                const float r = 210;
                tile.AddArc(24, 24, r * 2, r * 2, 180, 90); tile.AddArc(1000 - r * 2, 24, r * 2, r * 2, 270, 90);
                tile.AddArc(1000 - r * 2, 1000 - r * 2, r * 2, r * 2, 0, 90); tile.AddArc(24, 1000 - r * 2, r * 2, r * 2, 90, 90);
                tile.CloseFigure();
                using var dusk = new LinearGradientBrush(new Rectangle(0, 0, 1024, 1024), C("#2C6673"), C("#132730"), LinearGradientMode.Vertical);
                g.FillPath(dusk, tile);
            }
            // The coil: a thick ring that thins to the tail, drawn as overlapping discs.
            using (var coil = new LinearGradientBrush(new Rectangle(0, 100, 1024, 860), C("#B4E3A4"), C("#3F8C74"), LinearGradientMode.Vertical))
                for (var i = 0; i <= 300; i++)
                {
                    var t = i / 300f;
                    var angle = (128 + t * 318) * MathF.PI / 180;
                    var thick = 30 + 82 * MathF.Sin(MathF.Min(1, t * 1.25f) * MathF.PI / 2);
                    float x = 512 + 318 * MathF.Cos(angle), y = 512 + 318 * MathF.Sin(angle);
                    g.FillEllipse(coil, x - thick, y - thick, thick * 2, thick * 2);
                }
            RoundWindow(g, 512, 500, 168);
            // Horns, then the head resting across the bottom right.
            Fill(g, C("#F0E2B6"), .4f, P(770, 640), P(850, 560), P(950, 520), P(900, 610), P(846, 690));
            Fill(g, C("#A5DA9C"), .5f, P(830, 640), P(872, 730), P(830, 830), P(690, 884), P(520, 900), P(436, 862), P(452, 802), P(560, 770), P(660, 700), P(740, 632));
            using var lid = new Pen(C("#143029"), 30) { StartCap = LineCap.Round, EndCap = LineCap.Round };
            g.DrawCurve(lid, new[] { P(660, 768), P(700, 792), P(752, 776) }, .5f);
        }
        while (big.Width / 2 >= size) { var half = Resize(big, big.Width / 2); big.Dispose(); big = half; }
        if (big.Width != size) { var exact = Resize(big, size); big.Dispose(); big = exact; }
        return big;
    }

    private static Bitmap Resize(Bitmap source, int size)
    {
        var result = new Bitmap(size, size, PixelFormat.Format32bppArgb);
        using var g = Canvas(result);
        g.InterpolationMode = InterpolationMode.HighQualityBicubic;
        using var edges = new ImageAttributes();
        edges.SetWrapMode(WrapMode.TileFlipXY);
        g.DrawImage(source, new Rectangle(0, 0, size, size), 0, 0, source.Width, source.Height, GraphicsUnit.Pixel, edges);
        return result;
    }

    /// <summary>A Windows icon file with every usual size, each stored as PNG.</summary>
    public static byte[] IconFile()
    {
        var images = new[] { 16, 20, 24, 32, 40, 48, 64, 128, 256 }.Select(size =>
        {
            using var bitmap = DrawIcon(size);
            using var png = new MemoryStream();
            bitmap.Save(png, ImageFormat.Png);
            return (Size: size, Data: png.ToArray());
        }).ToArray();
        using var file = new MemoryStream();
        using var writer = new BinaryWriter(file);
        writer.Write((ushort)0); writer.Write((ushort)1); writer.Write((ushort)images.Length);
        var offset = 6 + 16 * images.Length;
        foreach (var (size, data) in images)
        {
            writer.Write((byte)(size % 256)); writer.Write((byte)(size % 256)); writer.Write((ushort)0);
            writer.Write((ushort)1); writer.Write((ushort)32); writer.Write(data.Length); writer.Write(offset);
            offset += data.Length;
        }
        foreach (var (_, data) in images) writer.Write(data);
        writer.Flush();
        return file.ToArray();
    }
}
