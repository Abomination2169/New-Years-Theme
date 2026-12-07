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
#include <vector>

using namespace UnityEngine;

DECLARE_CLASS_CODEGEN(NewYears, BallGlitterDriver, UnityEngine::MonoBehaviour) {
    DECLARE_INSTANCE_METHOD(void, Update);
};
DEFINE_TYPE(NewYears, BallGlitterDriver);

namespace NewYears::ball {
    static SafePtrUnity<GameObject> root;
    void StartGlitter();
    static SafePtrUnity<Texture2D> bulbTexture;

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
        bulbTexture = texture;
        StartGlitter();
        INFO("New Year's: transparent PNG ball billboard created");
    }

    static SafePtrUnity<GameObject> glitterHost;
    static ArrayW<Color> originalPixels;
    static ArrayW<Color> animatedPixels;
    static std::vector<int> bulbs;
    static int texWidth = 0;
    static float nextFrame = 0;

    void StopGlitter() {
        if (bulbTexture && originalPixels) {
            bulbTexture->SetPixels(originalPixels, 0);
            bulbTexture->Apply(false, false);
        }
        originalPixels = nullptr;
        animatedPixels = nullptr;
        bulbs.clear();
        if (glitterHost) GameObject::Destroy(glitterHost.ptr());
        glitterHost = nullptr;
    }

    void StartGlitter() {
        if (glitterHost) return;
        if (!root) { Create(); return; }
        if (!bulbTexture || !bulbTexture->get_isReadable()) {
            WARNING("New Years: bulb texture is not CPU readable");
            return;
        }
        texWidth = bulbTexture->get_width();
        originalPixels = bulbTexture->GetPixels(0);
        animatedPixels = ArrayW<Color>(originalPixels.size());
        bulbs.clear();
        for (int i=0; i<originalPixels.size(); ++i) {
            const auto c = originalPixels[i];
            animatedPixels[i] = c;
            const float lo = std::min(c.r,std::min(c.g,c.b));
            const float hi = std::max(c.r,std::max(c.g,c.b));
            if (c.a > 0.65f && lo > 0.48f && hi-lo < 0.24f) bulbs.push_back(i);
        }
        nextFrame = 0;
        glitterHost = GameObject::New_ctor("NewYearsBulbStripeDriver");
        glitterHost->transform->SetParent(root->transform, false);
        glitterHost->AddComponent<NewYears::BallGlitterDriver*>();
    }

    void TickGlitter() {
        if (!glitterHost || !root || !bulbTexture || !animatedPixels || texWidth <= 0) return;
        const float t = Time::get_realtimeSinceStartup();
        if (t < nextFrame) return;
        nextFrame = t + 0.12f;
        const Color palette[6] = {Color(1,0.2f,0.3f,1),Color(0.2f,0.65f,1,1),Color(0.8f,0.25f,1,1),Color(0.2f,1,0.45f,1),Color(1,0.8f,0.2f,1),Color(1,1,1,1)};
        const float height = float(bulbTexture->get_height());
        for (int i : bulbs) {
            const float x = float(i % texWidth)/texWidth;
            const float y = float(i / texWidth)/height;
            const float stripe = (y + 0.35f*x)*10.0f - t*1.6f;
            const int band = int(std::floor(stripe));
            const float f = stripe - std::floor(stripe);
            const float intensity = 0.35f + 0.65f * (0.5f - 0.5f*std::cos(f*6.283185f));
            const auto p = palette[(band%6+6)%6];
            const auto c = originalPixels[i];
            animatedPixels[i] = Color(p.r*intensity,p.g*intensity,p.b*intensity,c.a);
        }
        bulbTexture->SetPixels(animatedPixels,0);
        bulbTexture->Apply(false,false);
    }

    void Destroy() {
        StopGlitter();
        if (root) {
            GameObject::Destroy(root.ptr());
            root = nullptr;
            bulbTexture = nullptr;
        }
    }
}

void NewYears::BallGlitterDriver::Update() { NewYears::ball::TickGlitter(); }
