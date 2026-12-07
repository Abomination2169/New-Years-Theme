#include "main.hpp"
#include "logging.hpp"
#include "assets.hpp"
#include "bsml/shared/Helpers/utilities.hpp"
#include "UnityEngine/GameObject.hpp"
#include "UnityEngine/Transform.hpp"
#include "UnityEngine/PrimitiveType.hpp"
#include "UnityEngine/MeshRenderer.hpp"
#include "UnityEngine/Material.hpp"
#include "UnityEngine/Shader.hpp"
#include "UnityEngine/Texture2D.hpp"
#include "UnityEngine/Color.hpp"
#include "UnityEngine/Vector3.hpp"
#include "UnityEngine/Quaternion.hpp"
#include "UnityEngine/Time.hpp"
#include "UnityEngine/MonoBehaviour.hpp"
#include "custom-types/shared/macros.hpp"
#include <cmath>
#include <algorithm>

using namespace UnityEngine;

DECLARE_CLASS_CODEGEN(NewYears, BallGlitterDriver, UnityEngine::MonoBehaviour) {
    DECLARE_INSTANCE_METHOD(void, Update);
};
DEFINE_TYPE(NewYears, BallGlitterDriver);

namespace NewYears::ball {
    static SafePtrUnity<GameObject> root;

    void Create() {
        if (root) return;
        auto logo = GameObject::Find("SaberLogo");
        if (!logo) {
            WARNING("New Year's: SaberLogo anchor not found");
            return;
        }

        // Increase billboard dimensions by 33% over the original 4.3 units while retaining the top-edge alignment with SABER.
        // One transparent, textured quad replaces the 100+ primitive spheres.
        auto quad = GameObject::CreatePrimitive(PrimitiveType::Quad);
        if (!quad) return;
        quad->name = "NewYearsMidnightBall";
        const Vector3 p = logo->transform->position;
        quad->transform->position = Vector3(p.x - 0.30f, p.y - 4.3595f, p.z + 0.15f);
        quad->transform->rotation = Quaternion::get_identity();
        quad->transform->localScale = Vector3(5.719f, 5.719f, 1.0f);

        auto renderer = quad->GetComponent<MeshRenderer*>();
        auto shader = Shader::Find("Sprites/Default");
        if (!renderer || !shader) {
            WARNING("New Year's: PNG billboard renderer/shader unavailable");
            GameObject::Destroy(quad);
            return;
        }
        auto material = renderer->get_material();
        if (!material) {
            GameObject::Destroy(quad);
            return;
        }
        auto texture = BSML::Utilities::LoadTextureRaw(
            static_cast<ArrayW<uint8_t>>(IncludedAssets::new_year_crystal_ball_png));
        if (!texture) {
            WARNING("New Year's: PNG billboard texture unavailable");
            GameObject::Destroy(quad);
            return;
        }
        material->set_shader(shader);
        material->SetTexture(StringW("_MainTex"), texture);
        material->SetColor(StringW("_Color"), Color(1, 1, 1, 1));
        root = quad;
        INFO("New Year's: transparent PNG ball billboard created");
    }

    static SafePtrUnity<GameObject> glitterHost;
    static SafePtrUnity<Material> ballLighting;
    static float celebrationStart = 0.0f;

    void StopGlitter() {
        if (ballLighting) ballLighting->SetColor(StringW("_Color"), Color(1, 1, 1, 1));
        ballLighting = nullptr;
        if (glitterHost) GameObject::Destroy(glitterHost.ptr());
        glitterHost = nullptr;
    }

    void StartGlitter() {
        if (glitterHost) return;
        Create();
        if (!root) return;
        auto renderer = root->GetComponent<MeshRenderer*>();
        if (!renderer) return;
        ballLighting = renderer->get_material();
        if (!ballLighting) return;
        celebrationStart = Time::get_realtimeSinceStartup();
        glitterHost = GameObject::New_ctor("NewYearsBallLightingDriver");
        glitterHost->transform->SetParent(root->transform, false);
        glitterHost->AddComponent<NewYears::BallGlitterDriver*>();
    }

    void TickGlitter() {
        if (!glitterHost || !root || !ballLighting) return;
        const float t = Time::get_realtimeSinceStartup() - celebrationStart;
        const float phase = t * 0.85f;
        const float shimmer = 0.88f + 0.12f * std::sin(t * 3.1f);
        const float white = 0.25f + 0.25f * (0.5f + 0.5f * std::sin(t * 0.63f));
        auto channel = [&](float offset) {
            return shimmer * (white + (1.0f - white) * (0.5f + 0.5f * std::cos(phase + offset)));
        };
        ballLighting->SetColor(StringW("_Color"), Color(channel(0), channel(2.094395f), channel(4.188790f), 1));
    }

    void Destroy() {
        StopGlitter();
        if (root) {
            GameObject::Destroy(root.ptr());
            root = nullptr;
        }
    }
}

void NewYears::BallGlitterDriver::Update() { NewYears::ball::TickGlitter(); }
