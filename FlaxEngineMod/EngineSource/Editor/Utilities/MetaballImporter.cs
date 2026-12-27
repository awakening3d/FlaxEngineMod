using System;
using System.Collections.Generic;
using System.Globalization;
using System.IO;
using System.Text.RegularExpressions;
using FlaxEngine;

namespace FlaxEditor.Content.Import
{
    public static class MetaballImporter
    {
        // 匹配 "key: value" 段：逗号后紧跟 标识符: 时才切分
        private static readonly Regex KeyValueSplit = new Regex(@",\s*(?=\w+\s*:)", RegexOptions.Compiled);
        private static readonly Regex KeyValue = new Regex(@"^(\w+)\s*:\s*(.+)$", RegexOptions.Compiled);

        /// <summary>
        /// 从导出文件导入一个 metaball family，在场景中创建 Metaball actor 并填充元素。
        /// 按 object_count 读取元素，内容不足以实际为准，超出 object_count 不再读取。
        /// </summary>
        /// <param name="filepath">导出文件路径</param>
        /// <returns>创建好的 Metaball actor；失败返回 null</returns>
        public static Metaball ImportMetaballFamilyFromFile(string filepath)
        {
            if (string.IsNullOrEmpty(filepath) || !File.Exists(filepath))
            {
                Debug.LogError($"[MetaballImporter] 文件不存在: {filepath}");
                return null;
            }

            string[] lines;
            try
            {
                lines = File.ReadAllLines(filepath);
            }
            catch (Exception e)
            {
                Debug.LogError($"[MetaballImporter] 读取失败: {e.Message}");
                return null;
            }

            // ---- 头部 ----
            string family = "Metaball";
            int objectCount = int.MaxValue;
            float threshold = 0.6f;

            int i = 0;
            // 跳过空行和注释，读头部直到第一个元素行
            for (; i < lines.Length; i++)
            {
                string line = lines[i].Trim();
                if (line.Length == 0 || line.StartsWith("#"))
                    continue;

                if (line.StartsWith("family:", StringComparison.OrdinalIgnoreCase))
                {
                    family = line.Substring("family:".Length).Trim();
                }
                else if (line.StartsWith("object_count:", StringComparison.OrdinalIgnoreCase))
                {
                    int.TryParse(line.Substring("object_count:".Length).Trim(), out objectCount);
                }
                else if (line.StartsWith("threshold:", StringComparison.OrdinalIgnoreCase))
                {
                    float.TryParse(line.Substring("threshold:".Length).Trim(),
                        NumberStyles.Float, CultureInfo.InvariantCulture, out threshold);
                }
                else
                {
                    // 第一个元素行
                    break;
                }
            }


            // ---- 创建 Actor ----
            if (Level.ScenesCount == 0)
            {
                Debug.LogError("[MetaballImporter] No scene is open; cannot create Metaball actor.");
                return null;
            }

            var actor = new Metaball();
            actor.Name = family;
            actor.Threshold = threshold;

            // 用 Level.SpawnActor 加入场景
            if (Level.SpawnActor(actor))
            {
                Debug.LogError("[MetaballImporter] Failed to spawn Metaball actor.");
                return null;
            }


            // ---- 解析元素 ----
            int read = 0;
            for (; i < lines.Length && read < objectCount; i++)
            {
                string line = lines[i].Trim();
                if (line.Length == 0 || line.StartsWith("#"))
                    continue;

                if (!TryParseElement(line, out var fields))
                {
                    Debug.LogWarning($"[MetaballImporter] 无法解析行 {i + 1}: {line}");
                    continue;
                }

                if (!fields.TryGetValue("type", out string typeStr))
                {
                    Debug.LogWarning($"[MetaballImporter] 缺少 type 字段，行 {i + 1}");
                    continue;
                }

                if (!Enum.TryParse(typeStr, true, out MetaballElementType type))
                {
                    Debug.LogWarning($"[MetaballImporter] 未知 type: {typeStr}");
                    continue;
                }

                var elem = actor.AddElement(type);
                if (elem == null)
                    continue;

                ApplyCommonFields(fields, elem);
                ApplyTypeFields(fields, elem, type);
                read++;
            }

            Debug.Log($"[MetaballImporter] Imported family '{family}': objects={objectCount}, elements={read}");

            if (read < objectCount)
                Debug.LogWarning($"[MetaballImporter] Expected {objectCount} elements, got {read}");
            else if (i < lines.Length)
                Debug.Log($"[MetaballImporter] Read {objectCount} elements, ignored remaining lines");

            actor.MarkDirty();
            return actor;
        }

        // ==================== 解析工具 ====================

        private static bool TryParseElement(string line, out Dictionary<string, string> fields)
        {
            fields = new Dictionary<string, string>(StringComparer.OrdinalIgnoreCase);

            // 先按 ", key:" 切段
            string[] parts = KeyValueSplit.Split(line);
            foreach (string part in parts)
            {
                var m = KeyValue.Match(part.Trim());
                if (!m.Success)
                    continue;
                fields[m.Groups[1].Value] = m.Groups[2].Value.Trim();
            }
            return fields.Count > 0;
        }

        private static float ParseFloat(Dictionary<string, string> f, string key, float def = 0f)
        {
            if (f.TryGetValue(key, out string s) &&
                float.TryParse(s, NumberStyles.Float, CultureInfo.InvariantCulture, out float v))
                return v;
            return def;
        }

        private static Vector3 ParseVec3(Dictionary<string, string> f, string key, Vector3 def)
        {
            if (!f.TryGetValue(key, out string s))
                return def;
            string[] p = s.Split(',');
            if (p.Length < 3)
                return def;
            if (float.TryParse(p[0].Trim(), NumberStyles.Float, CultureInfo.InvariantCulture, out float x) &&
                float.TryParse(p[1].Trim(), NumberStyles.Float, CultureInfo.InvariantCulture, out float y) &&
                float.TryParse(p[2].Trim(), NumberStyles.Float, CultureInfo.InvariantCulture, out float z))
                return new Vector3(x, y, z);
            return def;
        }

        private static Quaternion ParseQuat(Dictionary<string, string> f, string key, Quaternion def)
        {
            if (!f.TryGetValue(key, out string s))
                return def;
            string[] p = s.Split(',');
            if (p.Length < 4)
                return def;
            if (float.TryParse(p[0].Trim(), NumberStyles.Float, CultureInfo.InvariantCulture, out float w) &&
                float.TryParse(p[1].Trim(), NumberStyles.Float, CultureInfo.InvariantCulture, out float x) &&
                float.TryParse(p[2].Trim(), NumberStyles.Float, CultureInfo.InvariantCulture, out float y) &&
                float.TryParse(p[3].Trim(), NumberStyles.Float, CultureInfo.InvariantCulture, out float z))
                return new Quaternion(x, y, z, w);
            return def;
        }

        // ==================== 字段应用 ====================


        /// <summary>
        /// Converts rotation from export space to Flax world space.
        /// Export position was transformed to Flax by (px, py, -pz) (z reflection),
        /// so rotation must be transformed with the same reflection.
        /// </summary>
        private static Quaternion ConvertRotation(Quaternion q)
        {
            // h = R @ M, R = 绕 x 轴 -90°，M = x 镜像（镜像忽略，胶囊沿 X 对称）
            // Rotation_flax = R * q_export
            var R = Quaternion.RotationAxis(Vector3.UnitX, -Mathf.Pi * 0.5f);
            return R * q;
        }

        private const float UnitScale = 100.0f;

        private static void ApplyCommonFields(Dictionary<string, string> f, MetaballElement elem)
        {
            var pos = ParseVec3(f, "position", Vector3.Zero);
            elem.Position = new Vector3(pos.X, pos.Y, -pos.Z) * UnitScale;

            var rot = ParseQuat(f, "rotation", Quaternion.Identity);
            elem.Rotation = ConvertRotation(rot);

            elem.Scale = ParseVec3(f, "scale", Vector3.One);
            elem.Stiffness = ParseFloat(f, "stiffness", 1f);
        }

        private static void ApplyTypeFields(Dictionary<string, string> f, MetaballElement elem, MetaballElementType type)
        {
            switch (type)
            {
                case MetaballElementType.Ball:
                    if (elem is MetaballBall ball)
                        ball.Radius = ParseFloat(f, "radius", 1f) * UnitScale;
                    break;

                case MetaballElementType.Capsule:
                    if (elem is MetaballCapsule cap)
                    {
                        cap.Radius = ParseFloat(f, "radius", 1f) * UnitScale;
                        cap.SizeX = ParseFloat(f, "size_x", 1f) * UnitScale;
                    }
                    break;

                case MetaballElementType.Ellipsoid:
                    if (elem is MetaballEllipsoid ell)
                    {
                        ell.Size = new Vector3(
                            ParseFloat(f, "size_x", 1f) * UnitScale,
                            ParseFloat(f, "size_y", 1f) * UnitScale,
                            ParseFloat(f, "size_z", 1f) * UnitScale);
                    }
                    break;

                case MetaballElementType.Cube:
                    if (elem is MetaballCube cube)
                    {
                        cube.Size = new Vector3(
                            ParseFloat(f, "size_x", 1f) * UnitScale,
                            ParseFloat(f, "size_y", 1f) * UnitScale,
                            ParseFloat(f, "size_z", 1f) * UnitScale);
                        cube.Radius = ParseFloat(f, "radius", 1f) * UnitScale;
                    }
                    break;

                case MetaballElementType.Plane:
                    if (elem is MetaballPlane plane)
                    {
                        plane.SizeX = ParseFloat(f, "size_x", 1f) * UnitScale;
                        plane.SizeY = ParseFloat(f, "size_y", 1f) * UnitScale;
                        plane.Radius = ParseFloat(f, "radius", 1f) * UnitScale;
                    }
                    break;
            }
        }




    }
}
