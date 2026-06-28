/*
* Viry3D
* OpenPose JSON data parser — loads BODY_25 keypoint sequences
*/

#pragma once

#include "math/Vector3.h"
#include "string/String.h"
#include "container/Vector.h"
#include "io/File.h"
#include "Engine.h"
#include "Debug.h"
#include "json/json.h"
#include <cstring>

namespace Viry3D
{
    enum PoseKeypointId
    {
        POSE_NOSE = 0,
        POSE_NECK = 1,
        POSE_R_SHOULDER = 2,
        POSE_R_ELBOW = 3,
        POSE_R_WRIST = 4,
        POSE_L_SHOULDER = 5,
        POSE_L_ELBOW = 6,
        POSE_L_WRIST = 7,
        POSE_MID_HIP = 8,
        POSE_R_HIP = 9,
        POSE_R_KNEE = 10,
        POSE_R_ANKLE = 11,
        POSE_L_HIP = 12,
        POSE_L_KNEE = 13,
        POSE_L_ANKLE = 14,
        POSE_R_EYE = 15,
        POSE_L_EYE = 16,
        POSE_R_EAR = 17,
        POSE_L_EAR = 18,
        POSE_L_BIG_TOE = 19,
        POSE_L_SMALL_TOE = 20,
        POSE_L_HEEL = 21,
        POSE_R_BIG_TOE = 22,
        POSE_R_SMALL_TOE = 23,
        POSE_R_HEEL = 24,
        POSE_KEYPOINT_COUNT = 25,
    };

    struct PoseKeypoint
    {
        Vector3 position;
        float confidence;

        PoseKeypoint(): confidence(0) { }
    };

    struct PoseFrame
    {
        PoseKeypoint keypoints[POSE_KEYPOINT_COUNT];
        float timestamp;

        PoseFrame(): timestamp(0) { }
    };

    struct PoseSequence
    {
        Vector<PoseFrame> frames;
        float fps;
        float duration;

        PoseSequence(): fps(30), duration(0) { }

        static PoseSequence LoadFromFile(const String& path)
        {
            PoseSequence seq;
            String full_path = Engine::Instance()->GetDataPath() + "/" + path;

            if (!File::Exist(full_path))
            {
                Log("PoseSequence: file not found: %s", full_path.CString());
                return seq;
            }

            String json_str = File::ReadAllText(full_path);
            Json::Value root;
            auto reader = Ref<Json::CharReader>(Json::CharReaderBuilder().newCharReader());
            const char* begin = json_str.CString();
            const char* end = begin + json_str.Size();

            if (!reader->parse(begin, end, &root, nullptr))
            {
                Log("PoseSequence: failed to parse JSON: %s", path.CString());
                return seq;
            }

            if (root.isMember("fps"))
            {
                seq.fps = root["fps"].asFloat();
            }

            if (root.isMember("frames"))
            {
                const Json::Value& frames_arr = root["frames"];
                for (uint32_t i = 0; i < frames_arr.size(); ++i)
                {
                    PoseFrame frame;
                    frame.timestamp = (float)i / seq.fps;
                    ParsePeople(frames_arr[i], frame);
                    seq.frames.Add(frame);
                }
            }
            else if (root.isMember("people"))
            {
                PoseFrame frame;
                frame.timestamp = 0;
                ParsePeople(root, frame);
                seq.frames.Add(frame);
            }

            if (seq.frames.Size() > 0)
            {
                seq.duration = (float)seq.frames.Size() / seq.fps;
            }

            Log("PoseSequence: loaded %d frames at %.0f fps (%.2fs) from %s",
                seq.frames.Size(), seq.fps, seq.duration, path.CString());
            return seq;
        }

    private:
        static void ParsePeople(const Json::Value& frame_root, PoseFrame& frame)
        {
            const Json::Value& people = frame_root["people"];
            if (!people.isArray() || people.size() == 0) return;

            const Json::Value& person = people[0u];

            if (person.isMember("pose_keypoints_3d"))
            {
                const Json::Value& kp = person["pose_keypoints_3d"];
                int count = (int)kp.size() / 4;
                if (count > POSE_KEYPOINT_COUNT) count = POSE_KEYPOINT_COUNT;
                for (int i = 0; i < count; ++i)
                {
                    frame.keypoints[i].position.x = kp[i * 4 + 0].asFloat();
                    frame.keypoints[i].position.y = kp[i * 4 + 1].asFloat();
                    frame.keypoints[i].position.z = kp[i * 4 + 2].asFloat();
                    frame.keypoints[i].confidence = kp[i * 4 + 3].asFloat();
                }
            }
            else if (person.isMember("pose_keypoints_2d"))
            {
                const Json::Value& kp = person["pose_keypoints_2d"];
                int count = (int)kp.size() / 3;
                if (count > POSE_KEYPOINT_COUNT) count = POSE_KEYPOINT_COUNT;
                for (int i = 0; i < count; ++i)
                {
                    frame.keypoints[i].position.x = kp[i * 3 + 0].asFloat();
                    frame.keypoints[i].position.y = kp[i * 3 + 1].asFloat();
                    frame.keypoints[i].position.z = 0;
                    frame.keypoints[i].confidence = kp[i * 3 + 2].asFloat();
                }
            }
        }
    };
}
