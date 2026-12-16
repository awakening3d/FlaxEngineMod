// Copyright (c) Wojciech Figat. All rights reserved.

using FlaxEditor.Tools.Terrain.Paint;
using FlaxEngine;
//using static System.Runtime.InteropServices.JavaScript.JSType;

namespace FlaxEditor.Tools.Terrain.Sculpt
{
    /// <summary>
    /// Sculpt tool mode. Edits terrain heightmap by moving area affected by brush up or down.
    /// </summary>
    /// <seealso cref="FlaxEditor.Tools.Terrain.Sculpt.Mode" />
    [HideInEditor]
    public sealed class SculptMode : Mode
    {

        [EditorOrder(10), Tooltip("heightmap scale for importing to terrain")]
        public float HeightmapScale = 90000f;

        [EditorOrder(15), Tooltip("import Heightmap to terrain")]
        [Button("Import Heightmap")]
        private void ImportHeightmap()
        {
            var terrain = TerrainSplatmapImporter.GetSelectedTerrain();
            if (terrain == null)
            {
                MessageBox.Show(
                    Editor.Instance.Windows.MainWindow,
                    "Import failed:\n" + "Not Found Selected Terrain!",
                    "Heightmap Import Error",
                    MessageBoxButtons.OK,
                    MessageBoxIcon.Error);

                return;
            }

            string initialFolder = null;
            // 返回值 true = 取消，false = 成功
            if (FileSystem.ShowOpenFileDialog(
                    Editor.Instance.Windows.MainWindow,
                    initialFolder,
                    TerrainSplatmapImporter.ImageFileFilter,
                    false,
                    "Select HeightMap",
                    out var files))
            {
                return;   // 取消
            }

            if (files == null || files.Length == 0) return;

            var path = files[0];

            // 执行导入
            string error = TerrainHeightmapImporter.Import(terrain, HeightmapScale, path);
            if (!string.IsNullOrEmpty(error))
            {
                MessageBox.Show(
                    Editor.Instance.Windows.MainWindow,
                    "Import failed:\n" + error,
                    "Heightmap Import Error",
                    MessageBoxButtons.OK,
                    MessageBoxIcon.Error);
            }

        }
        /// <inheritdoc />
        public override bool SupportsNegativeApply => true;

        /// <inheritdoc />
        public override unsafe void ApplyBrushToPatch(ref ApplyParams p)
        {
            var strength = p.Strength * 1000.0f;
            var brushPosition = p.Gizmo.CursorPosition;

            // Apply brush modification
            Profiler.BeginEvent("Apply Brush");
            for (int z = 0; z < p.ModifiedSize.Y; z++)
            {
                var zz = z + p.ModifiedOffset.Y;
                for (int x = 0; x < p.ModifiedSize.X; x++)
                {
                    var xx = x + p.ModifiedOffset.X;
                    var sourceHeight = p.SourceHeightMap[zz * p.HeightmapSize + xx];

                    var samplePositionLocal = p.PatchPositionLocal + new Vector3(xx * FlaxEngine.Terrain.UnitsPerVertex, sourceHeight, zz * FlaxEngine.Terrain.UnitsPerVertex);
                    Vector3.Transform(ref samplePositionLocal, ref p.TerrainWorld, out Vector3 samplePositionWorld);

                    var paintAmount = p.Brush.Sample(ref brushPosition, ref samplePositionWorld);

                    p.TempBuffer[z * p.ModifiedSize.X + x] = sourceHeight + paintAmount * strength;
                }
            }
            Profiler.EndEvent();

            // Update terrain patch
            TerrainTools.ModifyHeightMap(p.Terrain, ref p.PatchCoord, p.TempBuffer, ref p.ModifiedOffset, ref p.ModifiedSize);
        }
    }
}
