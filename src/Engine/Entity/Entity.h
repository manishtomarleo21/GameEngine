#pragma once

#include <SDL3/SDL.h>
#include "Engine/Renderer/Texture.h"
#include "Engine/Animation/Animation.h"
#include <unordered_map>
#include <memory>

enum class ShapeType {
    Rectangle,
    Circle
};

enum class SlopeDirection {
    None,
    RisingRight,
    RisingLeft
};

class Entity {
    public:
        Entity(float x, float y, float w, float h);
        virtual ~Entity() = default;

        virtual void Update(float deltaTime);
        virtual void Renderer(SDL_Renderer* renderer);

        float GetX() const { return m_X; }
        float GetY() const { return m_Y; }
        float GetW() const { return m_W; }
        float GetH() const { return m_H; }

        void SetPosition(float x, float y);
        void SetSize(float w, float h);
        void SetColor(Uint8 r, Uint8 g, Uint8 b);
        void SetVelocity(float vx, float vy);

        void SetTexture(std::shared_ptr<Texture> texture);
        std::shared_ptr<Texture> GetTexture() const { return m_Texture; }

        void AddVelocity(float vx, float vy);
        void SetGravityScale(float scale);     // 1.0 = normal gravity, 0.0 = no gravity
        void SetBounciness(float value);        // 0.0 = no bounce, 1.0 = perfect bounce
        
        float GetVelX() const { return m_VelX; }
        float GetVelY() const { return m_VelY; }
        float GetBounciness() const { return m_Bounciness; }
        float GetGravityScale() const { return m_GravityScale; } 

        void SetFriction(float friction);          // 0.0 = no friction, 1.0 = full stop
        float GetFriction() const { return m_Friction; }

        void SetShape(ShapeType shape);
        ShapeType GetShape() const { return m_Shape; }

        Uint8 GetColorR() const { return m_ColorR; }
        Uint8 GetColorG() const { return m_ColorG; }
        Uint8 GetColorB() const { return m_ColorB; }

        void AddAnimation(const std::string& name, Animation anim);
        void PlayAnimation(const std::string& name);
        void StopAnimation();
        bool HasAnimation() const { return m_CurrentAnim != nullptr; }
        void SetFlipHorizontal(bool flip) { m_FlipH = flip; }
        bool GetFlipHorizontal() const { return m_FlipH; }
        void PauseAnimation(bool pause);

        void SetRotation(float degrees);
        float GetRotation() const { return m_Rotation; }
        void SetVisible(bool visible) { m_Visible = visible; }
        bool IsVisible() const { return m_Visible; }
        void SetFlipVertical(bool flip) { m_FlipV = flip; }
        bool GetFlipVertical() const { return m_FlipV; }

        void SetPivot(float x, float y);   // 0..1 range
        float GetPivotX() const { return m_PivotX; }
        float GetPivotY() const { return m_PivotY; }
        void SetSpriteOffset(float x, float y) { m_SpriteOffsetX = x; m_SpriteOffsetY = y; }
        float GetSpriteOffsetX() const { return m_SpriteOffsetX; }
        float GetSpriteOffsetY() const { return m_SpriteOffsetY; }

        Animation* GetCurrentAnimation() { return m_CurrentAnim; }
        int GetAnimationFrameCount() const;
        int GetCurrentFrameIndex() const;
        void SetCurrentFrameIndex(int index);
        bool AddAnimationFrame(float u, float v, float w, float h, float duration);

        void SetName(const std::string& name) { m_Name = name; }
        const std::string& GetName() const { return m_Name; }

        void SetFrameTextures(const std::vector<std::shared_ptr<Texture>>& frames, float frameTime = 0.10f);
        void PlayFrames(bool loop = true);
        void StopFrames();

        void SetSolid(bool solid) { m_Solid = solid; }
        bool IsSolid() const { return m_Solid; }

        void SetCollider(float offsetX, float offsetY, float colW, float colH);
        void SetUseCustomCollider(bool enabled) { m_UseCustomCollider = enabled; }
        bool UseCustomCollider() const { return m_UseCustomCollider; }
        void SetAutoColliderFromImage(bool enabled);
        bool UseAutoColliderFromImage() const { return m_AutoColliderFromImage; }

        void GetColliderRect(float& outX, float& outY, float& outW, float& outH) const;
        float GetColOffsetX() const { return m_ColOffsetX; }
        float GetColOffsetY() const { return m_ColOffsetY; }
        float GetColW() const { return m_ColW; }
        float GetColH() const { return m_ColH; }
        void SetSlopeDirection(SlopeDirection direction) { m_SlopeDirection = direction; }
        SlopeDirection GetSlopeDirection() const { return m_SlopeDirection; }

        void SetSortOrder(int order) { m_SortOrder = order; }
        int  GetSortOrder() const { return m_SortOrder; }

    private:
        float m_X, m_Y;
        float m_W, m_H;
        float m_VelX = 0.0f;
        float m_VelY = 0.0f;
        float m_GravityScale = 0.0f;   // 0 by default (so existing entities don't fall)
        float m_Bounciness = 0.5f;  
        float m_Friction = 0.0f;
        float m_Rotation = 0.0f; //degree
        float m_PivotX = 0.5f;  // center by default
        float m_PivotY = 0.5f;
        float m_SpriteOffsetX = 0.0f;
        float m_SpriteOffsetY = 0.0f;
        bool m_FlipH = false;
        bool m_Visible = true;
        bool m_FlipV = false;
        int   m_FrameIndex = 0;
        float m_FrameTime  = 0.10f;
        float m_FrameTimer = 0.0f;
        bool  m_FramesPlaying = false;
        bool  m_FramesLoop = true;
        bool m_Solid = false;
        bool  m_UseCustomCollider = false;
        bool m_AutoColliderFromImage = false;
        float m_ColOffsetX = 0.0f;
        float m_ColOffsetY = 0.0f;
        float m_ColW = 0.0f;
        float m_ColH = 0.0f;
        SlopeDirection m_SlopeDirection = SlopeDirection::None;
        int m_SortOrder = 0;
        

        Uint8 m_ColorR = 255;
        Uint8 m_ColorG = 255;
        Uint8 m_ColorB = 255;

        std::shared_ptr<Texture> m_Texture;
        ShapeType m_Shape = ShapeType::Rectangle;
        
        std::unordered_map<std::string, Animation> m_Animations;
        Animation* m_CurrentAnim = nullptr;

        std::string m_Name = "Entity";
        std::vector<std::shared_ptr<Texture>> m_FrameTextures;
};