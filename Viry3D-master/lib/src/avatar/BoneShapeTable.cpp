/*
* Viry3D
* Copyright 2014-2019 by Stack - stackos@qq.com
*
* Licensed under the Apache License, Version 2.0 (the "License");
* you may not use this file except in compliance with the License.
* You may obtain a copy of the License at
*
*     http://www.apache.org/licenses/LICENSE-2.0
*
* Unless required by applicable law or agreed to in writing, software
* distributed under the License is distributed on an "AS IS" BASIS,
* WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
* See the License for the specific language governing permissions and
* limitations under the License.
*/

#include "BoneShapeTable.h"
#include "Debug.h"
#include "io/File.h"
#include "math/Mathf.h"

#include <stdlib.h>

namespace Viry3D
{
    // Channel count per keyframe: position xyz, rotation xyz, scale xyz.
    static const int CHANNELS_PER_KEY = 9;
    // Each key group in the keyframe table is a key index plus the 9 channels.
    static const int TOKENS_PER_KEY = CHANNELS_PER_KEY + 1;

    static const Vector<BoneShapeCategoryEntry> g_empty_entries;

    // The category-name tables ship as UTF-16LE with a BOM while every other
    // table is plain ASCII, so decoding has to be decided per file.
    static String ReadTableText(const String& path)
    {
        if (!File::Exist(path))
        {
            return String();
        }

        ByteBuffer buffer = File::ReadAllBytes(path);
        int size = buffer.Size();
        const byte* bytes = buffer.Bytes();

        if (size >= 2 && bytes[0] == 0xFF && bytes[1] == 0xFE)
        {
            // UTF-16LE -> UTF-8 so the CJK category labels render instead of
            // degrading to '?'; bone names are ASCII and pass through unchanged
            Vector<char> chars;
            for (int i = 2; i + 1 < size; i += 2)
            {
                unsigned int unit = (unsigned int) (bytes[i] | (bytes[i + 1] << 8));
                unsigned int cp;
                if (unit >= 0xD800 && unit <= 0xDBFF && i + 3 < size)
                {
                    unsigned int low = (unsigned int) (bytes[i + 2] | (bytes[i + 3] << 8));
                    if (low >= 0xDC00 && low <= 0xDFFF)
                    {
                        cp = 0x10000 + ((unit - 0xD800) << 10) + (low - 0xDC00);
                        i += 2;
                    }
                    else
                    {
                        cp = 0xFFFD;
                    }
                }
                else if (unit >= 0xDC00 && unit <= 0xDFFF)
                {
                    cp = 0xFFFD;  // lone low surrogate
                }
                else
                {
                    cp = unit;
                }

                if (cp < 0x80)
                {
                    chars.Add((char) cp);
                }
                else if (cp < 0x800)
                {
                    chars.Add((char) (0xC0 | (cp >> 6)));
                    chars.Add((char) (0x80 | (cp & 0x3F)));
                }
                else if (cp < 0x10000)
                {
                    chars.Add((char) (0xE0 | (cp >> 12)));
                    chars.Add((char) (0x80 | ((cp >> 6) & 0x3F)));
                    chars.Add((char) (0x80 | (cp & 0x3F)));
                }
                else
                {
                    chars.Add((char) (0xF0 | (cp >> 18)));
                    chars.Add((char) (0x80 | ((cp >> 12) & 0x3F)));
                    chars.Add((char) (0x80 | ((cp >> 6) & 0x3F)));
                    chars.Add((char) (0x80 | (cp & 0x3F)));
                }
            }
            return chars.Size() > 0 ? String(&chars[0], chars.Size()) : String();
        }

        if (size >= 3 && bytes[0] == 0xEF && bytes[1] == 0xBB && bytes[2] == 0xBF)
        {
            return String((const char*) bytes + 3, size - 3);
        }

        return String((const char*) bytes, size);
    }

    static String TrimRow(const String& row)
    {
        int begin = 0;
        int end = row.Size();
        while (begin < end)
        {
            char c = row[begin];
            if (c != ' ' && c != '\t' && c != '\r' && c != '\n')
            {
                break;
            }
            ++begin;
        }
        while (end > begin)
        {
            char c = row[end - 1];
            if (c != ' ' && c != '\t' && c != '\r' && c != '\n')
            {
                break;
            }
            --end;
        }
        return row.Substring(begin, end - begin);
    }

    static Vector<String> SplitRows(const String& text)
    {
        Vector<String> rows;
        Vector<String> raw = text.Replace("\r\n", "\n").Replace("\r", "\n").Split("\n");
        for (int i = 0; i < raw.Size(); ++i)
        {
            String row = TrimRow(raw[i]);
            if (row.Size() > 0)
            {
                rows.Add(row);
            }
        }
        return rows;
    }

    static float ParseFloat(const String& token)
    {
        return (float) atof(TrimRow(token).CString());
    }

    static int ParseInt(const String& token)
    {
        return atoi(TrimRow(token).CString());
    }

    const Vector<BoneShapeCategoryEntry>& BoneShapeTable::GetCategoryEntries(int category_id) const
    {
        const Vector<BoneShapeCategoryEntry>* entries = nullptr;
        if (m_category_entries.TryGet(category_id, &entries))
        {
            return *entries;
        }
        return g_empty_entries;
    }

    bool BoneShapeTable::LoadBoneNames(const String& path, Vector<String>& names)
    {
        String text = ReadTableText(path);
        if (text.Size() == 0)
        {
            Log("bone shape table missing or empty: %s", path.CString());
            return false;
        }

        names = SplitRows(text);
        return names.Size() > 0;
    }

    bool BoneShapeTable::LoadCategoryMap(const String& path)
    {
        String text = ReadTableText(path);
        if (text.Size() == 0)
        {
            Log("bone shape category map missing or empty: %s", path.CString());
            return false;
        }

        Map<String, int> index_of_source;
        for (int i = 0; i < m_source_bone_names.Size(); ++i)
        {
            index_of_source.Add(m_source_bone_names[i], i);
        }

        Vector<String> rows = SplitRows(text);
        for (int i = 0; i < rows.Size(); ++i)
        {
            // categoryId, bone name, then one column per channel mask.
            Vector<String> columns = rows[i].Split("\t");
            if (columns.Size() < 2 + CHANNELS_PER_KEY)
            {
                Log("bone shape category row %d has %d columns, expected %d: %s",
                    i, columns.Size(), 2 + CHANNELS_PER_KEY, path.CString());
                return false;
            }

            BoneShapeCategoryEntry entry;
            entry.source_bone_name = TrimRow(columns[1]);
            for (int m = 0; m < CHANNELS_PER_KEY; ++m)
            {
                entry.axis_mask[m] = ParseInt(columns[2 + m]) != 0;
            }

            const int* found = nullptr;
            if (index_of_source.TryGet(entry.source_bone_name, &found))
            {
                entry.source_bone_index = *found;
            }

            int category_id = ParseInt(columns[0]);
            if (!m_category_entries.Contains(category_id))
            {
                m_category_entries.Add(category_id, Vector<BoneShapeCategoryEntry>());
            }

            Vector<BoneShapeCategoryEntry>* entries = nullptr;
            m_category_entries.TryGet(category_id, &entries);
            entries->Add(entry);
        }

        return m_category_entries.Size() > 0;
    }

    bool BoneShapeTable::LoadKeyframes(const String& path)
    {
        String text = ReadTableText(path);
        if (text.Size() == 0)
        {
            Log("bone shape keyframe table missing or empty: %s", path.CString());
            return false;
        }

        Vector<String> rows = SplitRows(text);
        for (int i = 0; i < rows.Size(); ++i)
        {
            Vector<String> columns = rows[i].Split("\t");
            if (columns.Size() < 1 + TOKENS_PER_KEY)
            {
                Log("bone shape keyframe row %d has %d columns, expected at least %d: %s",
                    i, columns.Size(), 1 + TOKENS_PER_KEY, path.CString());
                return false;
            }

            int key_count = (columns.Size() - 1) / TOKENS_PER_KEY;
            if (m_key_count == 0)
            {
                m_key_count = key_count;
            }
            else if (m_key_count != key_count)
            {
                // Every bone must share a key count, otherwise a single slider
                // value would mean different things per bone.
                Log("bone shape keyframe row %d has %d keys, expected %d: %s",
                    i, key_count, m_key_count, path.CString());
                return false;
            }

            Vector<BoneShapeKey> keys(key_count);
            for (int k = 0; k < key_count; ++k)
            {
                // Skip the leading key index of each group.
                int base = 1 + k * TOKENS_PER_KEY + 1;
                BoneShapeKey& key = keys[k];
                key.position = Vector3(
                    ParseFloat(columns[base + 0]),
                    ParseFloat(columns[base + 1]),
                    ParseFloat(columns[base + 2]));
                key.rotation = Vector3(
                    ParseFloat(columns[base + 3]),
                    ParseFloat(columns[base + 4]),
                    ParseFloat(columns[base + 5]));
                key.scale = Vector3(
                    ParseFloat(columns[base + 6]),
                    ParseFloat(columns[base + 7]),
                    ParseFloat(columns[base + 8]));
            }

            m_keyframes.Add(TrimRow(columns[0]), keys);
        }

        return m_key_count > 0;
    }

    bool BoneShapeTable::LoadCategoryNames(const String& path)
    {
        String text = ReadTableText(path);
        if (text.Size() == 0)
        {
            // Labels are for display only, so a missing table is not fatal.
            return true;
        }

        m_category_names = SplitRows(text);
        return true;
    }

    bool BoneShapeTable::Load(
        const String& source_bone_names_path,
        const String& target_bone_names_path,
        const String& category_map_path,
        const String& keyframe_path,
        const String& category_names_path)
    {
        if (!this->LoadBoneNames(source_bone_names_path, m_source_bone_names))
        {
            return false;
        }
        if (!this->LoadBoneNames(target_bone_names_path, m_target_bone_names))
        {
            return false;
        }
        if (!this->LoadCategoryMap(category_map_path))
        {
            return false;
        }
        if (!this->LoadKeyframes(keyframe_path))
        {
            return false;
        }
        if (!this->LoadCategoryNames(category_names_path))
        {
            return false;
        }

        return true;
    }

    bool BoneShapeTable::SampleBone(const String& source_bone_name, float t, BoneShapeKey* out_key) const
    {
        const Vector<BoneShapeKey>* keys = nullptr;
        if (!m_keyframes.TryGet(source_bone_name, &keys) || keys->Size() == 0)
        {
            return false;
        }

        const Vector<BoneShapeKey>& frames = *keys;
        if (frames.Size() == 1)
        {
            *out_key = frames[0];
            return true;
        }

        float position = Mathf::Clamp01(t) * (frames.Size() - 1);
        int lower = (int) floorf(position);
        if (lower > frames.Size() - 2)
        {
            lower = frames.Size() - 2;
        }
        float alpha = position - lower;

        const BoneShapeKey& a = frames[lower];
        const BoneShapeKey& b = frames[lower + 1];

        out_key->position = Vector3::Lerp(a.position, b.position, alpha);
        out_key->scale = Vector3::Lerp(a.scale, b.scale, alpha);

        // Rotations are stored as euler degrees that can straddle the 360 wrap,
        // so interpolate the shortest arc per channel instead of the raw values.
        float euler_a[3] = { a.rotation.x, a.rotation.y, a.rotation.z };
        float euler_b[3] = { b.rotation.x, b.rotation.y, b.rotation.z };
        float euler_out[3];
        for (int i = 0; i < 3; ++i)
        {
            float delta = fmodf(euler_b[i] - euler_a[i], 360.0f);
            if (delta > 180.0f)
            {
                delta -= 360.0f;
            }
            else if (delta < -180.0f)
            {
                delta += 360.0f;
            }
            euler_out[i] = euler_a[i] + delta * alpha;
        }
        out_key->rotation = Vector3(euler_out[0], euler_out[1], euler_out[2]);

        return true;
    }
}
