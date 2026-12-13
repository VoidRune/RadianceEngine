using System;
using System.Drawing;
using System.Drawing.Drawing2D;
using System.Drawing.Imaging;
using System.IO;

public static class IconBake
{
    public static int Run(string source, string target, int size)
    {
        Directory.CreateDirectory(target);
        int count = 0;
        foreach (string path in Directory.GetFiles(source, "*.png"))
        {
            string name = Path.GetFileNameWithoutExtension(path);
            if (name.StartsWith("_"))
                continue;
            string output = Path.Combine(target, name + ".png");
            if (File.Exists(output) && File.GetLastWriteTimeUtc(output) >= File.GetLastWriteTimeUtc(path))
                continue;
            using (var input = new Bitmap(path))
            using (var result = new Bitmap(size, size, PixelFormat.Format32bppArgb))
            using (var g = Graphics.FromImage(result))
            using (var attributes = new ImageAttributes())
            {
                g.InterpolationMode = InterpolationMode.HighQualityBicubic;
                g.PixelOffsetMode = PixelOffsetMode.HighQuality;
                g.CompositingQuality = CompositingQuality.HighQuality;
                attributes.SetWrapMode(WrapMode.TileFlipXY);
                int side = Math.Min(input.Width, input.Height);
                g.DrawImage(input, new Rectangle(0, 0, size, size), (input.Width - side) / 2, (input.Height - side) / 2, side, side, GraphicsUnit.Pixel, attributes);
                result.Save(output, ImageFormat.Png);
            }
            count++;
        }
        return count;
    }
}
