#include <cstdio>
#include <cmath>
#include <cstring>

// Minimal stubs for Viry3D types needed by PoseStream/PoseSolver
// We only need the math types and JSON — not the full engine

#define VR_MAC 1
#define VR_GLES 1

#include "string/String.h"
#include "math/Vector3.h"
#include "math/Vector4.h"
#include "math/Quaternion.h"
#include "math/Mathf.h"
#include "io/File.h"
#include "Engine.h"
#include "Debug.h"
#include "animation/PoseStream.h"
#include "animation/PoseSolver.h"

using namespace Viry3D;

static int g_pass = 0, g_fail = 0;

#define CHECK(name, cond) do { \
    if (cond) { printf("  PASS: %s\n", name); g_pass++; } \
    else { printf("  FAIL: %s\n", name); g_fail++; } \
} while(0)

// Helper: build a PoseFrame from 3D keypoints
static PoseFrame MakeFrame(float kps[][3], int count, float conf = 1.0f)
{
    PoseFrame f;
    f.timestamp = 0;
    for (int i = 0; i < count && i < POSE_KEYPOINT_COUNT; ++i)
    {
        f.keypoints[i].position = Vector3(kps[i][0], kps[i][1], kps[i][2]);
        f.keypoints[i].confidence = conf;
    }
    return f;
}

static float QuatAngle(const Quaternion& q)
{
    float w = q.w;
    if (w > 1) w = 1;
    if (w < -1) w = -1;
    return 2.0f * acosf(fabsf(w)) * 180.0f / 3.14159265f;
}

void test_parse()
{
    printf("\n=== Section 2: Data Parse ===\n");

    // PARSE-1 to PARSE-4: Load the actual sample_dance.json
    String data_path = Engine::Instance()->GetDataPath();
    PoseSequence seq = PoseSequence::LoadFromFile("Resources/res/motion/sample_dance.json");

    CHECK("PARSE-1: frames > 0", seq.frames.Size() > 0);
    printf("    (frames=%d)\n", seq.frames.Size());

    // PARSE-2: MidHip confidence > 0 for all frames
    bool all_hip_conf = true;
    for (int i = 0; i < seq.frames.Size(); ++i)
    {
        if (seq.frames[i].keypoints[POSE_MID_HIP].confidence <= 0)
        {
            all_hip_conf = false;
            break;
        }
    }
    CHECK("PARSE-2: MidHip confidence > 0 all frames", all_hip_conf);

    // PARSE-3: frame count matches (sample_dance.json has 180 frames = 6s * 30fps)
    CHECK("PARSE-3: frame count = 180", seq.frames.Size() == 180);

    // PARSE-4: fps = 30
    CHECK("PARSE-4: fps = 30", fabsf(seq.fps - 30.0f) < 0.1f);
    printf("    (fps=%.1f)\n", seq.fps);
}

void test_solve()
{
    printf("\n=== Section 3: Bone Solve ===\n");

    PoseSolver solver;

    // SOLVE-1: T-pose frame -> rotations near identity
    // Standard T-pose: arms out horizontal, legs down, head up
    float tpose[25][3] = {
        {0, -350, 0},     // 0 Nose
        {0, -300, 0},     // 1 Neck
        {-80, -290, 0},   // 2 RShoulder
        {-160, -290, 0},  // 3 RElbow
        {-240, -290, 0},  // 4 RWrist
        {80, -290, 0},    // 5 LShoulder
        {160, -290, 0},   // 6 LElbow
        {240, -290, 0},   // 7 LWrist
        {0, 0, 0},        // 8 MidHip
        {-60, 10, 0},     // 9 RHip
        {-60, 200, 0},    // 10 RKnee
        {-60, 380, 0},    // 11 RAnkle
        {60, 10, 0},      // 12 LHip
        {60, 200, 0},     // 13 LKnee
        {60, 380, 0},     // 14 LAnkle
        {-20, -370, 0},   // 15 REye
        {20, -370, 0},    // 16 LEye
        {-40, -360, 0},   // 17 REar
        {40, -360, 0},    // 18 LEar
        {70, 400, 0},     // 19 LBigToe
        {50, 400, 0},     // 20 LSmallToe
        {60, 395, 0},     // 21 LHeel
        {-70, 400, 0},    // 22 RBigToe
        {-50, 400, 0},    // 23 RSmallToe
        {-60, 395, 0},    // 24 RHeel
    };
    PoseFrame tpose_frame = MakeFrame(tpose, 25);
    BoneSolveResult tpose_result = solver.Solve(tpose_frame);

    float max_angle = 0;
    for (int i = 0; i < SBONE_COUNT; ++i)
    {
        if (tpose_result.valid[i])
        {
            float angle = QuatAngle(tpose_result.rotations[i]);
            if (angle > max_angle) max_angle = angle;
        }
    }
    CHECK("SOLVE-1: T-pose max angle < 15 deg", max_angle < 15.0f);
    printf("    (max_angle=%.1f deg)\n", max_angle);

    // SOLVE-2: Right arm raised over head
    float raised[25][3];
    memcpy(raised, tpose, sizeof(tpose));
    // Move RElbow and RWrist above head
    raised[3][0] = -80; raised[3][1] = -450; raised[3][2] = 0;  // RElbow straight up from RShoulder
    raised[4][0] = -80; raised[4][1] = -550; raised[4][2] = 0;  // RWrist even higher

    PoseFrame raised_frame = MakeFrame(raised, 25);
    BoneSolveResult raised_result = solver.Solve(raised_frame);

    // RUpperArm should have significant rotation from default (pointing right) to pointing up
    bool r_upper_valid = raised_result.valid[SBONE_R_UPPER_ARM];
    float r_upper_angle = 0;
    if (r_upper_valid)
    {
        r_upper_angle = QuatAngle(raised_result.rotations[SBONE_R_UPPER_ARM]);
    }
    CHECK("SOLVE-2: R arm raised, RUpperArm angle > 45 deg", r_upper_valid && r_upper_angle > 45.0f);
    printf("    (angle=%.1f deg, valid=%d)\n", r_upper_angle, r_upper_valid);

    // SOLVE-3: Zero confidence -> bone not valid
    float zero_conf[25][3];
    memcpy(zero_conf, tpose, sizeof(tpose));
    PoseFrame zc_frame = MakeFrame(zero_conf, 25, 1.0f);
    // Set left shoulder and elbow confidence to 0
    zc_frame.keypoints[POSE_L_SHOULDER].confidence = 0;
    zc_frame.keypoints[POSE_L_ELBOW].confidence = 0;
    BoneSolveResult zc_result = solver.Solve(zc_frame);
    CHECK("SOLVE-3: zero conf L arm -> L upper arm not valid", !zc_result.valid[SBONE_L_UPPER_ARM]);
}

void test_compat()
{
    printf("\n=== Section 7: Data Compatibility ===\n");

    // COMPAT-1: Parse 2D-only OpenPose JSON
    // Write a temp file
    {
        const char* json2d =
            "{\"people\":[{\"pose_keypoints_2d\":["
            "0,350,1, 0,300,1, 80,290,1, 160,290,1, 240,290,1,"
            "80,290,1, 160,290,1, 240,290,1, 0,500,1,"
            "60,490,1, 60,300,1, 60,120,1, 60,490,1, 60,300,1, 60,120,1,"
            "20,370,1, 20,370,1, 40,360,1, 40,360,1,"
            "0,100,1, 0,100,1, 0,105,1, 0,100,1, 0,100,1, 0,105,1"
            "]}]}";
        String path = Engine::Instance()->GetDataPath() + "/Resources/res/motion/test_2d.json";
        File::WriteAllText(path, json2d);
    }
    PoseSequence seq2d = PoseSequence::LoadFromFile("Resources/res/motion/test_2d.json");
    CHECK("COMPAT-1: 2D single-frame parse", seq2d.frames.Size() == 1);

    // COMPAT-2: Parse 3D OpenPose JSON
    {
        const char* json3d =
            "{\"fps\":25,\"frames\":[{\"people\":[{\"pose_keypoints_3d\":["
            "0,350,0,1, 0,300,0,1, 80,290,0,1, 160,290,0,1, 240,290,0,1,"
            "80,290,0,1, 160,290,0,1, 240,290,0,1, 0,500,0,1,"
            "60,490,0,1, 60,300,0,1, 60,120,0,1, 60,490,0,1, 60,300,0,1, 60,120,0,1,"
            "20,370,0,1, 20,370,0,1, 40,360,0,1, 40,360,0,1,"
            "0,100,0,1, 0,100,0,1, 0,105,0,1, 0,100,0,1, 0,100,0,1, 0,105,0,1"
            "]}]},{\"people\":[{\"pose_keypoints_3d\":["
            "0,350,0,1, 0,300,0,1, 80,290,0,1, 160,290,0,1, 240,290,0,1,"
            "80,290,0,1, 160,290,0,1, 240,290,0,1, 0,500,0,1,"
            "60,490,0,1, 60,300,0,1, 60,120,0,1, 60,490,0,1, 60,300,0,1, 60,120,0,1,"
            "20,370,0,1, 20,370,0,1, 40,360,0,1, 40,360,0,1,"
            "0,100,0,1, 0,100,0,1, 0,105,0,1, 0,100,0,1, 0,100,0,1, 0,105,0,1"
            "]}]}]}";
        String path = Engine::Instance()->GetDataPath() + "/Resources/res/motion/test_3d.json";
        File::WriteAllText(path, json3d);
    }
    PoseSequence seq3d = PoseSequence::LoadFromFile("Resources/res/motion/test_3d.json");
    CHECK("COMPAT-2: 3D multi-frame parse", seq3d.frames.Size() == 2 && fabsf(seq3d.fps - 25.0f) < 0.1f);

    // COMPAT-3: Multi-person JSON -> takes first person, doesn't crash
    {
        const char* json_multi =
            "{\"people\":["
            "{\"pose_keypoints_2d\":[0,350,1, 0,300,1, 80,290,1, 160,290,1, 240,290,1,"
            "80,290,1, 160,290,1, 240,290,1, 0,500,1,"
            "60,490,1, 60,300,1, 60,120,1, 60,490,1, 60,300,1, 60,120,1,"
            "20,370,1, 20,370,1, 40,360,1, 40,360,1,"
            "0,100,1, 0,100,1, 0,105,1, 0,100,1, 0,100,1, 0,105,1]},"
            "{\"pose_keypoints_2d\":[100,350,1, 100,300,1, 180,290,1, 260,290,1, 340,290,1,"
            "180,290,1, 260,290,1, 340,290,1, 100,500,1,"
            "160,490,1, 160,300,1, 160,120,1, 160,490,1, 160,300,1, 160,120,1,"
            "120,370,1, 120,370,1, 140,360,1, 140,360,1,"
            "100,100,1, 100,100,1, 100,105,1, 100,100,1, 100,100,1, 100,105,1]}"
            "]}";
        String path = Engine::Instance()->GetDataPath() + "/Resources/res/motion/test_multi.json";
        File::WriteAllText(path, json_multi);
    }
    PoseSequence seq_multi = PoseSequence::LoadFromFile("Resources/res/motion/test_multi.json");
    CHECK("COMPAT-3: multi-person no crash, 1 frame", seq_multi.frames.Size() == 1);
}

void test_robust()
{
    printf("\n=== Section 8: Robustness ===\n");

    // ROBUST-1: non-existent file
    PoseSequence seq_missing = PoseSequence::LoadFromFile("Resources/res/motion/DOES_NOT_EXIST.json");
    CHECK("ROBUST-1: missing file -> 0 frames, no crash", seq_missing.frames.Size() == 0);

    // ROBUST-2: empty frames array
    {
        const char* json_empty = "{\"fps\":30,\"frames\":[]}";
        String path = Engine::Instance()->GetDataPath() + "/Resources/res/motion/test_empty.json";
        File::WriteAllText(path, json_empty);
    }
    PoseSequence seq_empty = PoseSequence::LoadFromFile("Resources/res/motion/test_empty.json");
    CHECK("ROBUST-2: empty frames -> 0 frames, no crash", seq_empty.frames.Size() == 0);

    // ROBUST-3: incomplete data (only 18 keypoints instead of 25)
    {
        // Only 18 keypoints (COCO format) = 18*3=54 floats in 2d
        const char* json_coco =
            "{\"people\":[{\"pose_keypoints_2d\":["
            "0,350,1, 0,300,1, 80,290,1, 160,290,1, 240,290,1,"
            "80,290,1, 160,290,1, 240,290,1, 0,500,1,"
            "60,490,1, 60,300,1, 60,120,1, 60,490,1, 60,300,1, 60,120,1,"
            "20,370,1, 20,370,1, 40,360,1"
            "]}]}";
        String path = Engine::Instance()->GetDataPath() + "/Resources/res/motion/test_coco.json";
        File::WriteAllText(path, json_coco);
    }
    PoseSequence seq_coco = PoseSequence::LoadFromFile("Resources/res/motion/test_coco.json");
    bool coco_ok = seq_coco.frames.Size() == 1;
    if (coco_ok)
    {
        // keypoints 18-24 should have confidence 0
        for (int i = 18; i < 25; ++i)
        {
            if (seq_coco.frames[0].keypoints[i].confidence > 0)
            {
                coco_ok = false;
                break;
            }
        }
    }
    CHECK("ROBUST-3: 18-keypoint COCO -> no crash, missing conf=0", coco_ok);
}

int main(int argc, char** argv)
{
    test_parse();
    test_solve();
    test_compat();
    test_robust();

    printf("\n========================================\n");
    printf("Results: %d PASS, %d FAIL\n", g_pass, g_fail);
    printf("========================================\n");

    // Cleanup temp files
    String base = Engine::Instance()->GetDataPath() + "/Resources/res/motion/";
    remove((base + "test_2d.json").CString());
    remove((base + "test_3d.json").CString());
    remove((base + "test_multi.json").CString());
    remove((base + "test_empty.json").CString());
    remove((base + "test_coco.json").CString());

    return g_fail > 0 ? 1 : 0;
}
