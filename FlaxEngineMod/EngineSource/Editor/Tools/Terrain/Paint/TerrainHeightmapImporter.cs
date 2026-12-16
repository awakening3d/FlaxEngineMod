using FlaxEngine;
using System;

namespace FlaxEditor.Tools.Terrain.Paint
{
    using Terrain = FlaxEngine.Terrain;

    /// <summary>
    /// 整地形高度图导入器：只写高度数据，法线由引擎在 ModifyHeightMap 内部重算。
    /// 支持 8/16-bit 单通道及 RGBA8。UV 映射与 TerrainSplatmapImporter 一致。
    /// </summary>
    public static class TerrainHeightmapImporter
    {
        // 返回 null = 成功，非 null = 错误信息
        public static string Import(Terrain terrain, float heightmapScale, string filePath)
        {
            if (terrain == null)
            {
                LogError(filePath, "No terrain selected.");
                return "No terrain selected.";
            }

            // Flax 惯例：返回 true = 失败
            if (Editor.DecodeTextureFileToPixels(filePath, out byte[] pixels, out PixelFormat format, out int width, out int height))
            {
                LogError(filePath, "Failed to decode texture file.");
                return $"Failed to decode file: {filePath}";
            }

            if (!TerrainImageSampler.IsFormatSupported(format))
            {
                string err = $"Unsupported pixel format: {format}. Supported: R8_UNorm, R16_UNorm, R8G8B8A8_UNorm(_sRGB), B8G8R8A8_UNorm(_sRGB), B8G8R8X8_UNorm(_sRGB)";
                LogError(filePath, err);
                return err;
            }

            string error = ApplyToTerrain(terrain, heightmapScale, pixels, format, width, height);
            if (error != null)
            {
                LogError(filePath, error);
                return error;
            }

            Debug.Log($"[HeightmapImport] Success: '{System.IO.Path.GetFileName(filePath)}' -> Terrain ({width}x{height}, {format})");
            Editor.Instance.Scene.MarkSceneEdited(terrain.Scene);
            return null;
        }

        private static string ApplyToTerrain(Terrain terrain, float heightmapScale, byte[] pixels, PixelFormat format, int srcW, int srcH)
        {
            int heightmapSize = terrain.HeightmapSize;   // 通常 509
            if (heightmapSize <= 1)
                return $"Invalid terrain heightmap size: {heightmapSize}";

            int patchCount = terrain.PatchesCount;
            if (patchCount <= 0)
                return "Terrain has no patches.";

            // 单轴 patch 数
            int patchGridX = 1, patchGridZ = 1;
            for (int i = 0; i < patchCount; i++)
            {
                terrain.GetPatchCoord(i, out var c);
                if (c.X + 1 > patchGridX) patchGridX = c.X + 1;
                if (c.Y + 1 > patchGridZ) patchGridZ = c.Y + 1;
            }

            float uvPerPatchX = 1.0f / patchGridX;
            float uvPerPatchZ = 1.0f / patchGridZ;
            float inv = 1.0f / (heightmapSize - 1);   // 1/508

            // 每个 patch 的 float 缓冲，复用避免反复分配
            var buffer = new float[heightmapSize * heightmapSize];
            var offset = Int2.Zero;
            var size = new Int2(heightmapSize, heightmapSize);

            for (int p = 0; p < patchCount; p++)
            {
                terrain.GetPatchCoord(p, out var patchCoord);

                float uvStartX = patchCoord.X * uvPerPatchX;
                float uvStartZ = patchCoord.Y * uvPerPatchZ;

                for (int z = 0; z < heightmapSize; z++)
                {
                    int row = z * heightmapSize;
                    for (int x = 0; x < heightmapSize; x++)
                    {
                        float u = uvStartX + x * inv * uvPerPatchX;
                        float v = uvStartZ + z * inv * uvPerPatchZ;
                        buffer[row + x] = heightmapScale * TerrainImageSampler.SampleBilinear(pixels, format, srcW, srcH, u, v);
                    }
                }

                // 调用 TerrainTools.ModifyHeightMap：内部会写 float、重算范围、重算法线。
                unsafe
                {
                    fixed (float* ptr = buffer)
                    {
                        var coord = patchCoord;
                        var off = offset;
                        var sz = size;

                        /*
                        float mn = float.MaxValue, mx = float.MinValue, sum = 0f;
                        for (int i = 0; i < buffer.Length; i++) { mn = Mathf.Min(mn, buffer[i]); mx = Mathf.Max(mx, buffer[i]); sum += buffer[i]; }
                        Debug.Log($"[HeightmapImport] patch({patchCoord.X},{patchCoord.Y}) sample min={mn} max={mx} avg={sum / buffer.Length}");
                        */
                        if (TerrainTools.ModifyHeightMap(terrain, ref coord, ptr, ref off, ref sz))
                            return $"Failed to write heightmap for patch ({patchCoord.X},{patchCoord.Y})";
                    }
                }
            }

            return null;   // 成功
        }

        private static void LogError(string filePath, string message)
        {
            Debug.LogError($"[HeightmapImport] Failed: '{System.IO.Path.GetFileName(filePath)}' - {message}");
        }
    }
}
