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
#include "UnityEngine/Vector3.hpp"
#include "UnityEngine/Quaternion.hpp"

using namespace UnityEngine;

namespace NewYears::ball {
    static SafePtrUnity<GameObject> root;
    static SafePtrUnity<GameObject> resultsLight;
    static SafePtrUnity<Material> resultsMaterial;

    void StopResultsLight() {
        if (resultsLight) {
            resultsLight->SetActive(false);
            GameObject::Destroy(resultsLight.ptr());
            resultsLight = nullptr;
        }
        if (resultsMaterial) {
            GameObject::Destroy(resultsMaterial.ptr());
            resultsMaterial = nullptr;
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

    // First test: static, localized highlight using the original alpha silhouette.
    // No texture writes, animation callbacks, or changes to the base renderer.
    void StartResultsLight() {
        if (resultsLight || !root) return;
        auto* baseRenderer = root->GetComponent<MeshRenderer*>();
        if (!baseRenderer) return;
        auto* baseMaterial = baseRenderer->get_sharedMaterial();
        if (!baseMaterial) return;
        auto* texture = baseMaterial->GetTexture(StringW("_MainTex"));
        auto* shader = Shader::Find("Sprites/Default");
        if (!texture || !shader) return;
        auto* quad = GameObject::CreatePrimitive(PrimitiveType::Quad);
        if (!quad) return;
        quad->SetActive(false);
        quad->name = "NewYearsResultsBallLight";
        auto* collider = quad->GetComponent<Collider*>();
        if (collider) { collider->set_enabled(false); GameObject::Destroy(collider); }
        auto* renderer = quad->GetComponent<MeshRenderer*>();
        if (!renderer) { GameObject::Destroy(quad); return; }
        auto* material = renderer->get_material();
        if (!material) { GameObject::Destroy(quad); return; }
        const auto p = root->transform->position;
        quad->transform->position = Vector3(p.x, p.y, p.z - 0.025f);
        quad->transform->rotation = root->transform->rotation;
        quad->transform->localScale = root->transform->localScale;
        material->set_shader(shader);
        material->SetTexture(StringW("_MainTex"), texture);
        material->SetColor(StringW("_Color"), Color(2.5f, 2.5f, 2.5f, 0.8f));
        material->set_renderQueue(3100);
        resultsMaterial = material;
        resultsLight = quad;
        quad->SetActive(true);
        INFO("New Year's: static results ball highlight active");
    }

    void Destroy() {
        StopResultsLight();
        if (root) {
            GameObject::Destroy(root.ptr());
            root = nullptr;
        }
    }
}
