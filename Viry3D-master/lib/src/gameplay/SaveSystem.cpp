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

#include "SaveSystem.h"
#include "../Engine.h"
#include "../io/File.h"
#include <sstream>

namespace Viry3D
{
    bool SaveSystem::Save(const String& name, const Json::Value& root)
    {
        Json::StreamWriterBuilder builder;
        builder["indentation"] = "\t";
        std::string text = Json::writeString(builder, root);

        ByteBuffer buffer((byte*) text.data(), (int) text.size());
        return File::WriteAllBytes(GetFullPath(name), buffer);
    }

    bool SaveSystem::Load(const String& name, Json::Value& root)
    {
        String path = GetFullPath(name);
        if (!File::Exist(path))
        {
            return false;
        }

        String text = File::ReadAllText(path);
        Json::CharReaderBuilder builder;
        std::string errors;
        std::istringstream stream(std::string(text.CString(), text.Size()));
        return Json::parseFromStream(builder, stream, &root, &errors);
    }

    bool SaveSystem::Exists(const String& name)
    {
        return File::Exist(GetFullPath(name));
    }

    String SaveSystem::GetFullPath(const String& name)
    {
        return Engine::Instance()->GetSavePath() + "/" + name + ".json";
    }
}
