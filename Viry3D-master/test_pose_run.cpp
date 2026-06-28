#include <cstdio>
#include <cmath>
#include <cstring>
#include <fstream>
#include <string>

#define VR_MAC 1
#define VR_GLES 1

// Hack: make Engine's private members accessible for our stub
#define private public

#include "string/String.h"
#include "math/Vector3.h"
#include "math/Vector4.h"
#include "math/Quaternion.h"
#include "math/Mathf.h"
#include "Debug.h"
#include "Engine.h"

#undef private

namespace Viry3D
{
    void Debug::LogString(const String& str, bool end_line)
    {
        printf("%s", str.CString());
    }

    static String g_data_path;

    class EnginePrivate {};

    Engine* Engine::m_instance = nullptr;

    Engine* Engine::Instance()
    {
        return m_instance;
    }

    const String& Engine::GetDataPath()
    {
        return g_data_path;
    }

    const String& Engine::GetSavePath()
    {
        return g_data_path;
    }

    Engine::Engine(void* w, int ww, int h, uint64_t f, void* g) : m_private(nullptr) {}
    Engine::~Engine() {}

    void InitFakeEngine(const char* data_path)
    {
        g_data_path = data_path;
        static char fake_instance[1024];
        memset(fake_instance, 0, sizeof(fake_instance));
        Engine::m_instance = reinterpret_cast<Engine*>(fake_instance);
    }
}

// File stub using stdio
#include "io/File.h"

namespace Viry3D
{
    bool File::Exist(const String& path)
    {
        std::ifstream is(path.CString(), std::ios::binary);
        bool exist = !(!is);
        if (exist) is.close();
        return exist;
    }

    ByteBuffer File::ReadAllBytes(const String& path)
    {
        ByteBuffer buffer;
        std::ifstream is(path.CString(), std::ios::binary);
        if (is)
        {
            is.seekg(0, std::ios::end);
            int size = (int)is.tellg();
            is.seekg(0, std::ios::beg);
            buffer = ByteBuffer(size);
            is.read((char*)buffer.Bytes(), size);
            is.close();
        }
        return buffer;
    }

    bool File::WriteAllBytes(const String& path, const ByteBuffer& buffer)
    {
        std::ofstream os(path.CString(), std::ios::binary);
        if (os)
        {
            os.write((const char*)buffer.Bytes(), buffer.Size());
            os.close();
            return true;
        }
        return false;
    }

    String File::ReadAllText(const String& path)
    {
        return String(File::ReadAllBytes(path));
    }

    bool File::WriteAllText(const String& path, const String& text)
    {
        ByteBuffer buffer((byte*)text.CString(), text.Size());
        return File::WriteAllBytes(path, buffer);
    }

    void File::Delete(const String& path) {}

    void File::Unzip(const String& path, const String& source, const String& dest, bool directory) {}

    void FreeBufferCallback(void* buffer, size_t size, void* user) {}
}

// Now include the actual pose headers
#include "animation/PoseStream.h"
#include "animation/PoseSolver.h"

using namespace Viry3D;

static int g_pass = 0, g_fail = 0;

#define CHECK(name, cond) do { \
    if (cond) { printf("  PASS: %s\n", name); g_pass++; } \
    else { printf("  FAIL: %s\n", name); g_fail++; } \
} while(0)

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

    PoseSequence seq = PoseSequence::LoadFromFile("Resources/res/motion/sample_dance.json");

    CHECK("PARSE-1: frames > 0", seq.frames.Size() > 0);
    printf("    (frames=%d)\n", seq.frames.Size());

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

    CHECK("PARSE-3: frame count = 180", seq.frames.Size() == 180);

    CHECK("PARSE-4: fps = 30", fabsf(seq.fps - 30.0f) < 0.1f);
    printf("    (fps=%.1f)\n", seq.fps);
}

void test_solve()
{
    printf("\n=== Section 3: Bone Solve ===\n");

    PoseSolver solver;

    float tpose[25][3] = {
        {0, -350, 0}, {0, -300, 0}, {-80, -290, 0}, {-160, -290, 0}, {-240, -290, 0},
        {80, -290, 0}, {160, -290, 0}, {240, -290, 0}, {0, 0, 0}, {-60, 10, 0},
        {-60, 200, 0}, {-60, 380, 0}, {60, 10, 0}, {60, 200, 0}, {60, 380, 0},
        {-20, -370, 0}, {20, -370, 0}, {-40, -360, 0}, {40, -360, 0},
        {70, 400, 0}, {50, 400, 0}, {60, 395, 0}, {-70, 400, 0}, {-50, 400, 0}, {-60, 395, 0},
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

    float raised[25][3];
    memcpy(raised, tpose, sizeof(tpose));
    raised[3][0] = -80; raised[3][1] = -450; raised[3][2] = 0;
    raised[4][0] = -80; raised[4][1] = -550; raised[4][2] = 0;

    PoseFrame raised_frame = MakeFrame(raised, 25);
    BoneSolveResult raised_result = solver.Solve(raised_frame);

    bool r_upper_valid = raised_result.valid[SBONE_R_UPPER_ARM];
    float r_upper_angle = 0;
    if (r_upper_valid)
    {
        r_upper_angle = QuatAngle(raised_result.rotations[SBONE_R_UPPER_ARM]);
    }
    CHECK("SOLVE-2: R arm raised, RUpperArm angle > 45 deg", r_upper_valid && r_upper_angle > 45.0f);
    printf("    (angle=%.1f deg, valid=%d)\n", r_upper_angle, r_upper_valid);

    float zero_conf[25][3];
    memcpy(zero_conf, tpose, sizeof(tpose));
    PoseFrame zc_frame = MakeFrame(zero_conf, 25, 1.0f);
    zc_frame.keypoints[POSE_L_SHOULDER].confidence = 0;
    zc_frame.keypoints[POSE_L_ELBOW].confidence = 0;
    BoneSolveResult zc_result = solver.Solve(zc_frame);
    CHECK("SOLVE-3: zero conf L arm -> L upper arm not valid", !zc_result.valid[SBONE_L_UPPER_ARM]);
}

void test_compat()
{
    printf("\n=== Section 7: Data Compatibility ===\n");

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

    PoseSequence seq_missing = PoseSequence::LoadFromFile("Resources/res/motion/DOES_NOT_EXIST.json");
    CHECK("ROBUST-1: missing file -> 0 frames, no crash", seq_missing.frames.Size() == 0);

    {
        const char* json_empty = "{\"fps\":30,\"frames\":[]}";
        String path = Engine::Instance()->GetDataPath() + "/Resources/res/motion/test_empty.json";
        File::WriteAllText(path, json_empty);
    }
    PoseSequence seq_empty = PoseSequence::LoadFromFile("Resources/res/motion/test_empty.json");
    CHECK("ROBUST-2: empty frames -> 0 frames, no crash", seq_empty.frames.Size() == 0);

    {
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
    const char* data_path = "/Users/tbsg/Viry3D/Viry3D-master/app/bin/Assets";
    if (argc > 1)
        data_path = argv[1];

    Viry3D::InitFakeEngine(data_path);
    printf("Data path: %s\n", data_path);

    test_parse();
    test_solve();
    test_compat();
    test_robust();

    printf("\n========================================\n");
    printf("Results: %d PASS, %d FAIL\n", g_pass, g_fail);
    printf("========================================\n");

    // Cleanup
    String base = Engine::Instance()->GetDataPath() + "/Resources/res/motion/";
    remove((base + "test_2d.json").CString());
    remove((base + "test_3d.json").CString());
    remove((base + "test_multi.json").CString());
    remove((base + "test_empty.json").CString());
    remove((base + "test_coco.json").CString());

    return g_fail > 0 ? 1 : 0;
}
