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
#include "UnityEngine/Collider.hpp"
#include "UnityEngine/Time.hpp"
#include "UnityEngine/MonoBehaviour.hpp"
#include "custom-types/shared/macros.hpp"
#include <algorithm>
#include <cmath>
#include "UnityEngine/Vector3.hpp"
#include "UnityEngine/Quaternion.hpp"

using namespace UnityEngine;

DECLARE_CLASS_CODEGEN(NewYears, ResultsBallPulse, UnityEngine::MonoBehaviour) {
    DECLARE_INSTANCE_METHOD(void, Update);
};
DEFINE_TYPE(NewYears, ResultsBallPulse);

namespace NewYears::ball {
    static SafePtrUnity<GameObject> root;
    static SafePtrUnity<GameObject> resultsLight;
    static SafePtrUnity<Material> resultsMaterial;
    static SafePtrUnity<Texture2D> resultsMask;
    static float pulseStart = 0;
    static float nextFrame = 0;
    static ArrayW<Color> bulbFrame;
    static int maskWidth = 0, maskHeight = 0;

    void StopResultsLight() {
        bulbFrame = nullptr;
        maskWidth = maskHeight = 0;
        if (resultsLight) {
            resultsLight->SetActive(false);
            GameObject::Destroy(resultsLight.ptr());
            resultsLight = nullptr;
        }
        if (resultsMaterial) {
            GameObject::Destroy(resultsMaterial.ptr());
            resultsMaterial = nullptr;
        }
        if (resultsMask) {
            GameObject::Destroy(resultsMask.ptr());
            resultsMask = nullptr;
        }
    }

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

    // Independent white bulb mask, with the earlier traveling stripe pattern.
    void StartResultsLight() {
        if (resultsLight) return;
        if (!root) Create();
        if (!root) { WARNING("New Years: results ball anchor unavailable"); return; }
        auto copy = BSML::Utilities::LoadTextureRaw(
            static_cast<ArrayW<uint8_t>>(IncludedAssets::new_year_crystal_ball_png));
        if (!copy) return;
        resultsMask = copy;
        if (!copy->get_isReadable()) { StopResultsLight(); return; }
        auto pixels = copy->GetPixels(0);
        if (!pixels) { StopResultsLight(); return; }
        maskWidth = copy->get_width();
        maskHeight = copy->get_height();
        if (maskWidth <= 0 || maskHeight <= 0) { StopResultsLight(); return; }
        int lit = 0;
        for (int i=0; i<pixels.size(); ++i) {
            auto c = pixels[i];
            float lo = std::min(c.r,std::min(c.g,c.b));
            float hi = std::max(c.r,std::max(c.g,c.b));
            bool bulb = c.a > .15f && lo > .40f && hi-lo < .30f;
            pixels[i] = Color(1,1,1,bulb ? 1.0f : 0.0f);
            if (bulb) ++lit;
        }
        bulbFrame = pixels;
        copy->SetPixels(pixels,0);
        copy->Apply(false,false);
        auto shader = Shader::Find("Sprites/Default");
        if (!shader) { StopResultsLight(); return; }
        auto quad = GameObject::CreatePrimitive(PrimitiveType::Quad);
        if (!quad) { StopResultsLight(); return; }
        resultsLight = quad;
        quad->SetActive(false);
        quad->name = "NewYearsResultsBallWhiteBulbs";
        auto collider = quad->GetComponent<Collider*>();
        if (collider) { collider->set_enabled(false); GameObject::Destroy(collider); }
        quad->transform->SetParent(root->transform,false);
        quad->transform->localPosition = Vector3(0,0,-0.12f);
        quad->transform->localScale = Vector3(1,1,1);
        auto renderer = quad->GetComponent<MeshRenderer*>();
        if (!renderer) { StopResultsLight(); return; }
        auto material = renderer->get_material();
        if (!material) { StopResultsLight(); return; }
        resultsMaterial = material;
        material->set_shader(shader);
        material->set_renderQueue(3100);
        material->SetTexture(StringW("_MainTex"),resultsMask.ptr());
        material->SetColor(StringW("_Color"),Color(1,1,1,1));
        pulseStart = Time::get_realtimeSinceStartup();
        nextFrame = 0;
        quad->AddComponent<NewYears::ResultsBallPulse*>();
        quad->SetActive(true);
        INFO("New Years: results white bulb mask active, {} lit pixels",lit);
    }

    void TickResultsLight() {
        if (!root || !resultsLight || !resultsMask || !bulbFrame || maskWidth <= 0 || maskHeight <= 0) return;
        float t = Time::get_realtimeSinceStartup() - pulseStart;
        if (t < nextFrame) return;
        nextFrame = t + .2f;
        for (int i=0; i<bulbFrame.size(); ++i) {
            if (bulbFrame[i].a <= 0) continue;
            // Sweep horizontal bands vertically, reversing smoothly at each end.
            float sweep = 0.5f - 0.5f*std::cos(t*3.14159265f);
            float stripe = (float(i/maskWidth)/maskHeight - sweep)*10;
            float phase = stripe - std::floor(stripe);
            float wave = .5f - .5f*std::cos(phase*6.283185f);
            bulbFrame[i] = Color(1,1,1,.12f + .88f*wave*wave);
        }
        resultsMask->SetPixels(bulbFrame,0);
        resultsMask->Apply(false,false);
    }

    void Destroy() {
        StopResultsLight();
        if (root) {
            GameObject::Destroy(root.ptr());
            root = nullptr;
        }
    }
}

void NewYears::ResultsBallPulse::Update() { NewYears::ball::TickResultsLight(); }
