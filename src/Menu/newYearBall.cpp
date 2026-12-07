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
#include "UnityEngine/TextureFormat.hpp"
#include "UnityEngine/Color.hpp"
#include "UnityEngine/Collider.hpp"
#include "UnityEngine/Time.hpp"
#include "UnityEngine/MonoBehaviour.hpp"
#include "custom-types/shared/macros.hpp"
#include <algorithm>
#include <cmath>
#include <array>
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
    static float nextFrame = 0;
    static ArrayW<Color> bulbFrame;
    static ArrayW<Color> bulbBase;
    static SafePtrUnity<Texture2D> twinkleTexture;
    static std::array<SafePtrUnity<GameObject>,8> twinkles{};
    static std::array<SafePtrUnity<Material>,8> twinkleMaterials{};
    static constexpr float tx[8]={-.18f,.05f,.19f,-.24f,-.06f,.24f,-.13f,.10f};
    static constexpr float ty[8]={.20f,.24f,.12f,-.03f,.04f,-.09f,-.20f,-.23f};
    static int maskWidth = 0, maskHeight = 0;

    void StopResultsLight() {
        for(int i=0;i<8;++i) {
            if(twinkles[i]) { twinkles[i]->SetActive(false); GameObject::Destroy(twinkles[i].ptr()); }
            twinkles[i]=nullptr;
            if(twinkleMaterials[i]) GameObject::Destroy(twinkleMaterials[i].ptr());
            twinkleMaterials[i]=nullptr;
        }
        if(twinkleTexture) GameObject::Destroy(twinkleTexture.ptr());
        twinkleTexture=nullptr;
        bulbFrame = nullptr;
        bulbBase = nullptr;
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
            bool bulb = lo > .48f && hi-lo < .24f;
            pixels[i] = Color(1,1,1,bulb ? c.a : 0.0f);
            if (bulb) ++lit;
        }
        bulbFrame = pixels;
        copy->SetPixels(pixels,0);
        copy->Apply(false,false);
        // A separate snapshot of the filtered bulb alpha is essential:
        // unselected transparent globe pixels must never be illuminated.
        bulbBase = copy->GetPixels(0);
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
        nextFrame = 0;
        quad->AddComponent<NewYears::ResultsBallPulse*>();
        quad->SetActive(true);
        // Recreate the supplied golden four-point glint with a transparent procedural texture.
        auto glint=Texture2D::New_ctor(64,64,TextureFormat::RGBA32,false);
        if(glint) {
            twinkleTexture=glint;
            auto pix=glint->GetPixels(0);
            for(int y=0;y<64;++y) for(int x=0;x<64;++x) {
                float u=std::abs((x-31.5f)/31.5f),v=std::abs((y-31.5f)/31.5f);
                float ray=std::max(0.f,1.f-u-v)*std::exp(-18.f*std::min(u,v));
                float core=std::exp(-80.f*(u*u+v*v));
                float halo=.20f*std::exp(-7.f*(u*u+v*v));
                float edge=std::max(0.f,1.f-std::max(u,v));
                pix[y*64+x]=Color(1,.84f+.16f*core,.38f+.62f*core,std::min(1.f,ray+core+halo)*std::min(1.f,edge*8.f));
            }
            glint->SetPixels(pix,0); glint->Apply(false,false);
            for(int i=0;i<8;++i) {
                auto q=GameObject::CreatePrimitive(PrimitiveType::Quad);
                if(!q) continue;
                twinkles[i]=q;
                q->SetActive(false);
                q->name="NewYearsCrystalTwinkle";
                auto col=q->GetComponent<Collider*>();
                if(col) { col->set_enabled(false); GameObject::Destroy(col); }
                q->transform->SetParent(quad->transform,false);
                q->transform->localPosition=Vector3(tx[i],ty[i],-.02f);
                q->transform->localScale=Vector3(.065f,.065f,1);
                auto rr=q->GetComponent<MeshRenderer*>();
                if(!rr) { q->SetActive(false); continue; }
                auto mm=rr->get_material();
                if(!mm) { q->SetActive(false); continue; }
                twinkleMaterials[i]=mm;
                mm->set_shader(shader);
                mm->set_renderQueue(3110);
                mm->SetTexture(StringW("_MainTex"),glint);
                mm->SetColor(StringW("_Color"),Color(1,1,1,.08f));
                q->SetActive(true);
            }
        }
        INFO("New Years: results white bulb mask active, {} lit pixels",lit);
    }

    void TickResultsLight() {
        if (!root || !resultsLight || !resultsMask || !bulbFrame || !bulbBase || maskWidth <= 0 || maskHeight <= 0) return;
        float t = Time::get_realtimeSinceStartup();
        for(int i=0;i<8;++i) {
            if(!twinkles[i] || !twinkleMaterials[i]) continue;
            float rate=1.10f+.23f*((i*5+3)%7);
            float phase=.79f*i*i+2.13f*i;
            float peak=std::max(0.0f,.82f*std::sin(t*rate+phase)+.18f*std::sin(t*(.37f+.06f*i)+phase*.31f));
            peak*=peak; peak*=peak;
            twinkleMaterials[i]->SetColor(StringW("_Color"),Color(1,1,1,.08f+.78f*peak));
            twinkles[i]->transform->localPosition=Vector3(tx[i]+.006f*std::sin(t*(.23f+.05f*i)+phase),ty[i]+.005f*std::cos(t*(.29f+.04f*i)+phase*.7f),-.02f);
        }
        if (t < nextFrame) return;
        nextFrame = t + .2f;
        // The six original hue bands made the upward motion apparent. With
        // monochrome white, a localized luminous crest restores that same
        // unmistakable bottom-to-top progression without tinting the globe.
        // One upward sweep lasts 3.2 seconds, then starts again at the bottom.
        float sweep = std::fmod(t / 3.2f, 1.0f);
        for (int i=0; i<bulbFrame.size(); ++i) {
            float baseAlpha = bulbBase[i].a;
            if (baseAlpha <= 0.0f) continue;
            float row = float(i/maskWidth)/float(maskHeight);
            // A little lateral slant echoes the original 620cb0a stripe shape.
            float column = float(i%maskWidth)/float(maskWidth);
            float position = row + .08f * (column - .5f);
            float distance = position - sweep;
            // Soft light front followed by a rapid falloff, not a whole-ball flash.
            float crest = std::exp(-45.0f * distance * distance);
            float strength = .10f + .90f * crest;
            bulbFrame[i] = Color(1,1,1,baseAlpha * strength);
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
