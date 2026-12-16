using FlaxEngine;
using System;

namespace FlaxEditor.Tools.Terrain.Paint
{
    /// <summary>
    /// 通用图像采样器：把解码后的像素按单通道归一化到 [0,1] float。
    /// 支持 R8/R16/RGBA8，双线性采样。高度导入/法线导入共用。
    /// </summary>
    internal static class TerrainImageSampler
    {
        public static bool IsFormatSupported(PixelFormat format)
        {
            switch (format)
            {
                case PixelFormat.R8_UNorm:
                case PixelFormat.R16_UNorm:
                case PixelFormat.R8G8B8A8_UNorm:
                case PixelFormat.B8G8R8A8_UNorm:
                case PixelFormat.B8G8R8X8_UNorm:
                case PixelFormat.R8G8B8A8_UNorm_sRGB:
                case PixelFormat.B8G8R8A8_UNorm_sRGB:
                case PixelFormat.B8G8R8X8_UNorm_sRGB:
                    return true;
                default:
                    return false;
            }
        }

        /// <summary>取单通道归一化值 [0,1]。R16 保留 16 位精度。</summary>
        public static float SampleSingleChannel(byte[] pixels, PixelFormat format, int width, int x, int y)
        {
            int idx = y * width + x;
            switch (format)
            {
                case PixelFormat.R8_UNorm:
                    return pixels[idx] / 255f;
                case PixelFormat.R16_UNorm:
                    {
                        int i = idx * 2;
                        ushort v16 = (ushort)(pixels[i] | (pixels[i + 1] << 8));
                        return v16 / 65535f;
                    }
                case PixelFormat.R8G8B8A8_UNorm:
                case PixelFormat.B8G8R8A8_UNorm:
                case PixelFormat.B8G8R8X8_UNorm:
                case PixelFormat.R8G8B8A8_UNorm_sRGB:
                case PixelFormat.B8G8R8A8_UNorm_sRGB:
                case PixelFormat.B8G8R8X8_UNorm_sRGB:
                    return pixels[idx * 4] / 255f;   // 取 R
                default:
                    return 0f;
            }
        }

        /// <summary>双线性采样，uv ∈ [0,1]，返回 [0,1] float。</summary>
        public static float SampleBilinear(byte[] pixels, PixelFormat format, int w, int h, float u, float v)
        {
            u = Mathf.Clamp(u, 0f, 1f);
            v = Mathf.Clamp(v, 0f, 1f);

            float fx = u * (w - 1);
            float fy = v * (h - 1);
            int x0 = (int)Math.Floor(fx);
            int y0 = (int)Math.Floor(fy);
            int x1 = Math.Min(x0 + 1, w - 1);
            int y1 = Math.Min(y0 + 1, h - 1);
            float dx = fx - x0;
            float dy = fy - y0;

            float p00 = SampleSingleChannel(pixels, format, w, x0, y0);
            float p10 = SampleSingleChannel(pixels, format, w, x1, y0);
            float p01 = SampleSingleChannel(pixels, format, w, x0, y1);
            float p11 = SampleSingleChannel(pixels, format, w, x1, y1);

            float a = Mathf.Lerp(p00, p10, dx);
            float b = Mathf.Lerp(p01, p11, dx);
            return Mathf.Clamp(Mathf.Lerp(a, b, dy), 0f, 1f);
        }
    }
}
