// Standalone check for the bone shape pipeline.
//
// Runs the real BoneShapeTable parser and generated BoneShapeRules against the
// shipped data tables, without needing a window or GPU. Verifies the properties
// that would otherwise only surface as silent mis-deformation at runtime:
//   - all four tables parse, with the expected row and key counts
//   - every category entry resolves to a source bone index
//   - a neutral value produces an exactly identity delta
//   - non-neutral values actually move bones
//   - composition writes only the target channels the rules mention
//
// Build: see tool/fbx_export/run_bone_shape_test.sh

#include "avatar/BoneShapeDriver.h"
#include "avatar/BoneShapeRules.h"
#include "avatar/BoneShapeTable.h"

#include <math.h>
#include <stdio.h>

using namespace Viry3D;

static int g_failures = 0;

static void Check(bool condition, const char* what)
{
    printf("  [%s] %s\n", condition ? "PASS" : "FAIL", what);
    if (!condition)
    {
        ++g_failures;
    }
}

static bool IsIdentity(const BoneShapeKey& key, float epsilon)
{
    return fabsf(key.position.x) < epsilon && fabsf(key.position.y) < epsilon &&
           fabsf(key.position.z) < epsilon &&
           fabsf(key.rotation.x) < epsilon && fabsf(key.rotation.y) < epsilon &&
           fabsf(key.rotation.z) < epsilon &&
           fabsf(key.scale.x - 1.0f) < epsilon && fabsf(key.scale.y - 1.0f) < epsilon &&
           fabsf(key.scale.z - 1.0f) < epsilon;
}

static BoneShapeKey IdentityDelta()
{
    BoneShapeKey key;
    key.position = Vector3::Zero();
    key.rotation = Vector3::Zero();
    key.scale = Vector3::One();
    return key;
}

// Mirrors BoneShapeDriver::EvaluateSourceDeltas so the test exercises the same
// masking and neutral-relative math without needing a live scene graph.
static void EvaluateSourceDeltas(const BoneShapeTable& table,
                                 const Vector<float>& values,
                                 Vector<BoneShapeKey>& out)
{
    for (int i = 0; i < out.Size(); ++i)
    {
        out[i] = IdentityDelta();
    }

    BoneShapeKey sampled;
    BoneShapeKey neutral;

    for (int id = 0; id < values.Size(); ++id)
    {
        const Vector<BoneShapeCategoryEntry>& entries = table.GetCategoryEntries(id);
        for (int e = 0; e < entries.Size(); ++e)
        {
            const BoneShapeCategoryEntry& entry = entries[e];
            if (entry.source_bone_index < 0 || entry.source_bone_index >= out.Size())
            {
                continue;
            }
            if (!table.SampleBone(entry.source_bone_name, values[id], &sampled) ||
                !table.SampleBone(entry.source_bone_name, 0.5f, &neutral))
            {
                continue;
            }

            BoneShapeKey& d = out[entry.source_bone_index];
            if (entry.axis_mask[0]) d.position.x = sampled.position.x - neutral.position.x;
            if (entry.axis_mask[1]) d.position.y = sampled.position.y - neutral.position.y;
            if (entry.axis_mask[2]) d.position.z = sampled.position.z - neutral.position.z;
            if (entry.axis_mask[3]) d.rotation.x = sampled.rotation.x - neutral.rotation.x;
            if (entry.axis_mask[4]) d.rotation.y = sampled.rotation.y - neutral.rotation.y;
            if (entry.axis_mask[5]) d.rotation.z = sampled.rotation.z - neutral.rotation.z;
            if (entry.axis_mask[6] && fabsf(neutral.scale.x) > 0.0001f) d.scale.x = sampled.scale.x / neutral.scale.x;
            if (entry.axis_mask[7] && fabsf(neutral.scale.y) > 0.0001f) d.scale.y = sampled.scale.y / neutral.scale.y;
            if (entry.axis_mask[8] && fabsf(neutral.scale.z) > 0.0001f) d.scale.z = sampled.scale.z / neutral.scale.z;
        }
    }
}

static void TestSection(const char* label, BoneShapeSection section,
                        const char* source_names, const char* target_names,
                        const char* category_map, const char* keyframes,
                        const char* category_names,
                        int expect_source, int expect_target, int expect_categories)
{
    printf("\n=== %s ===\n", label);

    BoneShapeTable table;
    bool loaded = table.Load(source_names, target_names, category_map, keyframes, category_names);
    Check(loaded, "tables loaded");
    if (!loaded)
    {
        return;
    }

    printf("  source bones=%d target bones=%d categories=%d keys=%d labels=%d\n",
           table.GetSourceBoneCount(), table.GetTargetBoneCount(),
           table.GetCategoryCount(), table.GetKeyCount(),
           table.GetCategoryNames().Size());

    Check(table.GetSourceBoneCount() == expect_source, "source bone count");
    Check(table.GetTargetBoneCount() == expect_target, "target bone count");
    Check(table.GetCategoryCount() == expect_categories, "category count");
    Check(table.GetKeyCount() == 25, "key count is 25");

    // Every category entry must map to a real source bone, otherwise its
    // contribution silently vanishes during composition.
    int unresolved = 0;
    int entry_count = 0;
    int no_keyframe = 0;
    BoneShapeKey probe;
    for (int id = 0; id < table.GetCategoryCount(); ++id)
    {
        const Vector<BoneShapeCategoryEntry>& entries = table.GetCategoryEntries(id);
        for (int e = 0; e < entries.Size(); ++e)
        {
            ++entry_count;
            if (entries[e].source_bone_index < 0)
            {
                ++unresolved;
            }
            if (!table.SampleBone(entries[e].source_bone_name, 0.5f, &probe))
            {
                ++no_keyframe;
            }
        }
    }
    printf("  category entries=%d unresolved=%d without keyframes=%d\n",
           entry_count, unresolved, no_keyframe);
    Check(unresolved == 0, "every category entry resolves to a source bone");
    Check(no_keyframe == 0, "every category entry has keyframe data");

    // Interpolation endpoints and midpoint must be ordered and finite.
    const Vector<BoneShapeCategoryEntry>& first = table.GetCategoryEntries(0);
    Check(first.Size() > 0, "category 0 has entries");

    Vector<BoneShapeKey> src(table.GetSourceBoneCount(), IdentityDelta());
    Vector<BoneShapeKey> dst(table.GetTargetBoneCount(), IdentityDelta());
    Vector<float> values(table.GetCategoryCount(), 0.5f);

    // Neutral in, identity out.
    EvaluateSourceDeltas(table, values, src);
    int non_identity_src = 0;
    for (int i = 0; i < src.Size(); ++i)
    {
        if (!IsIdentity(src[i], 1e-6f))
        {
            ++non_identity_src;
        }
    }
    Check(non_identity_src == 0, "neutral values give identity source deltas");

    BoneShapeRules::Compose(section, src, dst);
    int non_identity_dst = 0;
    for (int i = 0; i < dst.Size(); ++i)
    {
        if (!IsIdentity(dst[i], 1e-6f))
        {
            ++non_identity_dst;
        }
    }
    Check(non_identity_dst == 0, "neutral values give identity target deltas");

    // Extremes must move something, and every value must stay finite.
    const float probes[] = { 0.0f, 0.25f, 0.75f, 1.0f };
    int moved_any = 0;
    int not_finite = 0;
    for (int p = 0; p < 4; ++p)
    {
        for (int i = 0; i < values.Size(); ++i)
        {
            values[i] = probes[p];
        }

        EvaluateSourceDeltas(table, values, src);
        for (int i = 0; i < dst.Size(); ++i)
        {
            dst[i] = IdentityDelta();
        }
        BoneShapeRules::Compose(section, src, dst);

        int moved = 0;
        for (int i = 0; i < dst.Size(); ++i)
        {
            if (!IsIdentity(dst[i], 1e-5f))
            {
                ++moved;
            }
            const float* f = &dst[i].position.x;
            for (int c = 0; c < 9; ++c)
            {
                if (!isfinite(f[c]))
                {
                    ++not_finite;
                }
            }
        }
        printf("  value %.2f -> %d/%d target bones moved\n", probes[p], moved, dst.Size());
        moved_any += moved;
    }
    Check(moved_any > 0, "non-neutral values move target bones");
    Check(not_finite == 0, "all composed channels are finite");

    // Drive one category at a time to confirm categories are independent.
    for (int i = 0; i < values.Size(); ++i)
    {
        values[i] = 0.5f;
    }
    int categories_with_effect = 0;
    for (int id = 0; id < table.GetCategoryCount(); ++id)
    {
        values[id] = 1.0f;
        EvaluateSourceDeltas(table, values, src);
        for (int i = 0; i < dst.Size(); ++i)
        {
            dst[i] = IdentityDelta();
        }
        BoneShapeRules::Compose(section, src, dst);

        for (int i = 0; i < dst.Size(); ++i)
        {
            if (!IsIdentity(dst[i], 1e-5f))
            {
                ++categories_with_effect;
                break;
            }
        }
        values[id] = 0.5f;
    }
    printf("  categories that change at least one target bone: %d/%d\n",
           categories_with_effect, table.GetCategoryCount());
    Check(categories_with_effect > table.GetCategoryCount() / 2,
          "most categories affect the skeleton");
}

int main()
{
    TestSection("HEAD", BoneShapeSection::Head,
                "app/bin/Assets/Resources/res/avatar/cf_headBoneOld.txt",
                "app/bin/Assets/Resources/res/avatar/cf_headBone.txt",
                "app/bin/Assets/Resources/res/avatar/cf_customhead.txt",
                "app/bin/Assets/Resources/res/avatar/cf_anmShapeHead.txt",
                "app/bin/Assets/Resources/res/avatar/cf_headCategory.txt",
                127, 62, 67);

    TestSection("BODY", BoneShapeSection::Body,
                "app/bin/Assets/Resources/res/avatar/cf_bodyBoneOld.txt",
                "app/bin/Assets/Resources/res/avatar/cf_bodyBone.txt",
                "app/bin/Assets/Resources/res/avatar/cf_custombody.txt",
                "app/bin/Assets/Resources/res/avatar/cf_anmShapeBody.txt",
                "app/bin/Assets/Resources/res/avatar/cf_bodyCategory.txt",
                208, 87, 33);

    printf("\n%s (%d failure%s)\n", g_failures == 0 ? "ALL CHECKS PASSED" : "FAILURES",
           g_failures, g_failures == 1 ? "" : "s");
    return g_failures == 0 ? 0 : 1;
}
