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
    static SafePtrUnity<GameObject> stars[64][2];
    static SafePtrUnity<Material> starMaterial[8];
    static SafePtrUnity<Material> ballLighting;

    void StopGlitter() {
        if (glitterHost) GameObject::Destroy(glitterHost.ptr());
        glitterHost = nullptr;
        for (auto& pair : stars) for (auto& star : pair) star = nullptr;
        for (auto& m : starMaterial) { if (m) GameObject::Destroy(m.ptr()); m = nullptr; }
        if (ballLighting) ballLighting->SetColor(StringW("_Color"), Color(1,1,1,1));
        ballLighting = nullptr;
    }

    void StartGlitter() {
        if (glitterHost) return;
        Create();
        if (!root) return;
        auto shader = Shader::Find("Sprites/Default");
        if (!shader) return;
        glitterHost = GameObject::New_ctor("NewYearsBallGlitter");
        glitterHost->transform->SetParent(root->transform, false);
        auto ballRenderer = root->GetComponent<MeshRenderer*>();
        if (ballRenderer) ballLighting = ballRenderer->get_material();
        if (ballLighting) ballLighting->SetColor(StringW("_Color"), Color(2.5f,2.5f,2.5f,1));
        const Color palette[8] = {Color(1,0.25f,0.4f,1),Color(0.25f,0.7f,1,1),Color(0.8f,0.35f,1,1),Color(0.3f,1,0.6f,1),Color(1,0.8f,0.25f,1),Color(1,1,1,1),Color(0.3f,1,1,1),Color(1,0.45f,0.8f,1)};
        for (int k=0;k<8;++k) {
            starMaterial[k] = Material::New_ctor(shader);
            starMaterial[k]->set_renderQueue(3100);
            starMaterial[k]->SetColor(StringW("_Color"), palette[k]);
        }
        for (int i = 0; i < 64; ++i) {
            const float angle = i * 2.399963f;
            const float radius = 0.32f * std::sqrt((i + 0.5f) / 64.0f);
            for (int j = 0; j < 2; ++j) {
                auto q = GameObject::CreatePrimitive(PrimitiveType::Quad);
                if (!q) continue;
                q->transform->SetParent(glitterHost->transform, false);
                q->transform->localPosition = Vector3(radius * std::cos(angle), radius * std::sin(angle), -0.12f);
                auto renderer = q->GetComponent<MeshRenderer*>();
                if (renderer) renderer->set_sharedMaterial(starMaterial[i % 8].ptr());
                stars[i][j] = q;
                q->transform->localScale = Vector3(0.001f, 0.001f, 1);
            }
        }
        glitterHost->AddComponent<NewYears::BallGlitterDriver*>();
    }

    void TickGlitter() {
        if (!glitterHost || !root) return;
        const float t = Time::get_realtimeSinceStartup();
        for (int i = 0; i < 64; ++i) {
            float wave = std::max(0.0f, std::sin(t * (2.1f + i * 0.13f) + i * 2.4f));
            float size = 0.004f + 0.045f * wave * wave;
            if (stars[i][0]) stars[i][0]->transform->localScale = Vector3(size, size * 0.22f, 1);
            if (stars[i][1]) stars[i][1]->transform->localScale = Vector3(size * 0.22f, size, 1);
        }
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
