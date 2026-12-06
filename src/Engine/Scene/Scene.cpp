#include "Engine/Scene/Scene.h"
#include "Engine/Physics/Collision.h"
#include "Engine/Physics/Physics.h"
#include "Engine/Audio/Audio.h"
#include "Engine/Resources/TextureManager.h"
#include <algorithm>
#include <fstream>
#include <sstream>
#include <iostream>
#include <cmath>
#include <iomanip>
#include <limits>

void Scene::SetBackgroundLayers(
    std::shared_ptr<Texture> back,
    std::shared_ptr<Texture> front,
    float backFactor,
    float frontFactor
) {
    m_Backgrounds.clear();
    m_BackgroundBackPath = back ? back->GetPath() : "";
    m_BackgroundFrontPath = front ? front->GetPath() : "";
    m_BackgroundBackFactor = backFactor;
    m_BackgroundFrontFactor = frontFactor;
    if (back)  m_Backgrounds.push_back({ back,  backFactor,  0.0f });
    if (front) m_Backgrounds.push_back({ front, frontFactor, 0.0f });
}

void Scene::RenderBackgrounds(SDL_Renderer* renderer, float cameraX, float viewW, float viewH) {
    for (auto& layer : m_Backgrounds) {
        if (!layer.texture || !layer.texture->GetSDLTexture()) continue;

        float w = layer.texture->GetWidth();
        float h = layer.texture->GetHeight();

        // scale to view height
        float scale = viewH / h;
        float drawW = w * scale;
        float drawH = viewH;

        float offsetX = -std::fmod(cameraX * layer.scrollFactor, drawW);
        if (offsetX > 0) offsetX -= drawW;

        // draw twice for seamless scroll
        for (int i = 0; i < 3; ++i) {
            SDL_FRect dst = {
                offsetX + i * drawW,
                layer.y,
                drawW,
                drawH
            };
            SDL_RenderTexture(renderer, layer.texture->GetSDLTexture(), nullptr, &dst);
        }
    }
}

Scene::Scene() {
    // Create Player
    auto player = std::make_unique<Player>(100.0f, 200.0f, 80.0f, 80.0f);
    player->SetName("Player");
    m_Entities.push_back(std::move(player));
    m_Tilemap.Create(80, 40, 32);
    m_Tilemap.SetAllNonZeroSolid(true);
    if (m_Entities.size() > 1)
    {
        m_Entities[1]->SetGravityScale(1.0f);
        m_Entities[1]->SetBounciness(0.7f);
        m_Entities[1]->SetVelocity(100.0f, -200.0f); // optional starting velocity
    }
}

void Scene::Update(float deltaTime){
    for (size_t i = 0; i < m_Entities.size(); ++i) {
        auto& entity = m_Entities[i];
        if (!entity) continue;
        const float previousX = entity->GetX();
        const float previousY = entity->GetY();
        if (i == 0) {
            Player::UpdateControlledEntity(*entity, deltaTime, m_MovementMode);
        } else {
            entity->Update(deltaTime);
        }
        float x = entity->GetX();
        float y = entity->GetY();
        float w = entity->GetW();
        float h = entity->GetH();
        float vx = entity->GetVelX();
        float vy = entity->GetVelY();

        if (m_Tilemap.ResolveCollision(previousX, previousY, x, y, w, h, vx, vy)) {
            entity->SetPosition(x, y);
            entity->SetVelocity(vx, vy);
        }
    }
    m_Particles.Update(deltaTime);
    m_GoalEntity = -1;
    for (int i = 0; i < (int)m_Entities.size(); ++i) {
        if (m_Entities[i] && m_Entities[i]->GetName() == "Goal") {
            m_GoalEntity = i;
            break;
        }
    }
    // The player must collide with solid entities even in zero-gravity movement modes.
    for (size_t i = 0; i < m_Entities.size(); ++i) {
        const auto& entity = m_Entities[i];
        if (entity && (i == 0 || entity->GetGravityScale() > 0.0f)) {
            Collision::ProcessPlayerCollisions(*entity, m_Entities);
        }
    }
       if (!m_Win && CheckGoalReached()) {
        m_Win = true;

        if (Entity* goal = GetEntity(m_GoalEntity)) {
            float cx = goal->GetX() + goal->GetW() * 0.5f;
            float cy = goal->GetY() + goal->GetH() * 0.5f;
            m_Particles.EmitPreset(ParticlePreset::Explosion, cx, cy);
        }
    }
}

void Scene::Renderer(SDL_Renderer* renderer, float viewW, float viewH) {
    m_Tilemap.Render(renderer, m_Camera.GetX(), m_Camera.GetY(), viewW, viewH);
    std::vector<Entity*> drawList;
    drawList.reserve(m_Entities.size());
    for (auto& entity : m_Entities) {
        if (entity && entity->IsVisible()) {
            drawList.push_back(entity.get());
        }
    }

    std::stable_sort(drawList.begin(), drawList.end(), [](const Entity* a, const Entity* b) {
        if (a->GetSortOrder() != b->GetSortOrder()) {
            return a->GetSortOrder() < b->GetSortOrder();
        }
        return a->GetY() + a->GetH() < b->GetY() + b->GetH();
    });

    for (Entity* entity : drawList) {
        // Temporary offset by camera
        float originalX = entity->GetX();
        float originalY = entity->GetY();

        entity->SetPosition(originalX - m_Camera.GetX(), originalY - m_Camera.GetY());
        entity->Renderer(renderer);
        entity->SetPosition(originalX, originalY); // restore
    }
    m_Particles.Render(renderer, m_Camera.GetX(), m_Camera.GetY());
    // Highlight selected entity
    Entity* selected = GetSelectedEntityPtr();
    if (selected) {
        float x = selected->GetX() - m_Camera.GetX();
        float y = selected->GetY() - m_Camera.GetY();
        float w = selected->GetW();
        float h = selected->GetH();

        SDL_FRect outline = { x - 3.0f, y - 3.0f, w + 6.0f, h + 6.0f };

        SDL_SetRenderDrawColor(renderer, 255, 220, 50, 255); // yellow
        SDL_RenderRect(renderer, &outline);
    }
}

void Scene::KeepPlayerInBounds() {
    if (m_Entities.empty()) return;

    auto& player = m_Entities[0];
    float x = player->GetX();
    float y = player->GetY();
    float h = player->GetH();

    if (x < 0) x = 0;
    if (y < 0) y = 0;
    if (y + h > m_WorldHeight) y = m_WorldHeight - h;

    player->SetPosition(x, y);
}

void Scene::SetPlayerTexture(std::shared_ptr<Texture> texture){
    if (!m_Entities.empty() && texture) {
        m_Entities[0]->SetTexture(texture);
    }
}

void Scene::AddEntity(float x, float y, std::shared_ptr<Texture> texture){
    if(!texture) return;

    auto entity = std::make_unique<Entity>(x, y, texture->GetWidth(), texture->GetHeight());
    entity->SetTexture(texture);
    m_Entities.push_back(std::move(entity));
}

void Scene::UpdateCamera(float windowWidth, float windowHeight, float deltaTime) {
    if (m_Entities.empty()) return;

    float playerX = m_Entities[0]->GetX() + m_Entities[0]->GetW() / 2.0f;
    float playerY = m_Entities[0]->GetY() + m_Entities[0]->GetH() / 2.0f;

    m_Camera.Follow(playerX, playerY, windowWidth, windowHeight, deltaTime);
}

void Scene::EnableGravityOnEntity(size_t index, float gravityScale, float bounciness) {
    if (index >= m_Entities.size()) return;

    m_Entities[index]->SetGravityScale(gravityScale);
    m_Entities[index]->SetBounciness(bounciness);
}

void Scene::SetFloorY(float y) {
    m_FloorY = y;
}

void Scene::SetEntityFriction(size_t index, float friction){
    if(index < m_Entities.size()){
        m_Entities[index]->SetFriction(friction);
    }
}

void Scene::SetCameraBounds(float minX, float minY, float maxX, float maxY){
    m_Camera.SetBounds(minX, minY, maxX, maxY);
    m_Camera.EnableBounds(true);
    m_WorldWidth = std::max(0.0f, maxX - minX);
    m_WorldHeight = std::max(0.0f, maxY - minY);
}

size_t Scene::GetEntityCount() const {
    return m_Entities.size();
}

Entity* Scene::GetEntity(size_t index) {
    if (index >= m_Entities.size()) return nullptr;
    return m_Entities[index].get();
}

void Scene::SetBackgroundColor(float r, float g, float b) {
    m_BgR = r;
    m_BgG = g;
    m_BgB = b;
}

void Scene::GetBackgroundColor(float& r, float& g, float& b) const {
    r = m_BgR;
    g = m_BgG;
    b = m_BgB;
}

void Scene::CreateRectangleEntity(float x, float y, float w, float h, float r, float g, float b) {
    auto entity = std::make_unique<Entity>(x, y, w, h);
    entity->SetColor(
        static_cast<Uint8>(r * 255),
        static_cast<Uint8>(g * 255),
        static_cast<Uint8>(b * 255)
    );
    entity->SetName("Rectangle");
    m_Entities.push_back(std::move(entity));
}

void Scene::SetSelectedEntity(int index) {
    if (index >= 0 && index < static_cast<int>(m_Entities.size())) {
        m_SelectedEntity = index;
    } else {
        m_SelectedEntity = -1;
    }
}

Entity* Scene::GetSelectedEntityPtr() {
    if (m_SelectedEntity >= 0 && m_SelectedEntity < static_cast<int>(m_Entities.size())) {
        return m_Entities[m_SelectedEntity].get();
    }
    return nullptr;
}

void Scene::CreateCircleEntity(float x, float y, float radius, float r, float g, float b) {
    auto entity = std::make_unique<Entity>(x, y, radius * 2.0f, radius * 2.0f);
    entity->SetShape(ShapeType::Circle);
    entity->SetName("Circle");
    entity->SetColor(
        static_cast<Uint8>(r * 255),
        static_cast<Uint8>(g * 255),
        static_cast<Uint8>(b * 255)
    );
    m_Entities.push_back(std::move(entity));
}

void Scene::DeleteSelectedEntity() {
    if (m_SelectedEntity < 0 || m_SelectedEntity >= static_cast<int>(m_Entities.size())) {
        return;
    }

    Entity* e = m_Entities[m_SelectedEntity].get();
    if (e) {
        // Spawn destroy effect at entity center
        float cx = e->GetX() + e->GetW() * 0.5f;
        float cy = e->GetY() + e->GetH() * 0.5f;
        m_Particles.EmitPreset(ParticlePreset::Explosion, cx, cy);

        // Optional: play sound
        Audio::Get().PlaySound("click");
    }

    m_Entities.erase(m_Entities.begin() + m_SelectedEntity);
    m_SelectedEntity = -1; // clear selection
}

void Scene::DuplicateSelectedEntity() {
    Entity* selected = GetSelectedEntityPtr();
    if (!selected) return;

    // Create a copy slightly offset
    auto copy = std::make_unique<Entity>(
        selected->GetX() + 30.0f,
        selected->GetY() + 30.0f,
        selected->GetW(),
        selected->GetH()
    );

    copy->SetShape(selected->GetShape());
    copy->SetColor(selected->GetColorR(), selected->GetColorG(), selected->GetColorB());
    copy->SetGravityScale(selected->GetGravityScale());
    copy->SetBounciness(selected->GetBounciness());
    copy->SetFriction(selected->GetFriction());
    copy->SetVelocity(selected->GetVelX(), selected->GetVelY());
    copy->SetSpriteOffset(selected->GetSpriteOffsetX(), selected->GetSpriteOffsetY());
    copy->SetSolid(selected->IsSolid());
    copy->SetSlopeDirection(selected->GetSlopeDirection());
    copy->SetSortOrder(selected->GetSortOrder());

    copy->SetTexture(selected->GetTexture());

    m_Entities.push_back(std::move(copy));

    // Select the new duplicated entity
    m_SelectedEntity = static_cast<int>(m_Entities.size()) - 1;
}

bool Scene::SaveToFile(const std::string& path){
    std::ofstream file(path);
    if (!file.is_open()) {
        std::cerr << "Failed to save scene: " << path << std::endl;
        return false;
    }
    // Header
    file << "SCENE_VERSION 9\n";
    file << std::setprecision(std::numeric_limits<float>::max_digits10);
    // Background
    file << "BG " << m_BgR << " " << m_BgG << " " << m_BgB << "\n";
    file << "MOVEMENT_MODE " << static_cast<int>(m_MovementMode) << "\n";
    file << "BACKGROUND_LAYERS "
         << std::quoted(m_BackgroundBackPath) << " " << m_BackgroundBackFactor << " "
         << std::quoted(m_BackgroundFrontPath) << " " << m_BackgroundFrontFactor << "\n";

    if (const auto tileset = m_Tilemap.GetTileset()) {
        file << "TILESET " << std::quoted(tileset->GetPath()) << " "
             << m_Tilemap.GetTileSize() << " " << m_Tilemap.GetTilesPerRow() << "\n";
    }
    
    for (auto& entity : m_Entities) {
        if (!entity) continue;

        file << "ENTITY "
             << std::quoted(entity->GetName()) << " "
             << entity->GetX() << " "
             << entity->GetY() << " "
             << entity->GetW() << " "
             << entity->GetH() << " "
             << static_cast<int>(entity->GetShape()) << " "
             << static_cast<int>(entity->GetColorR()) << " "
             << static_cast<int>(entity->GetColorG()) << " "
             << static_cast<int>(entity->GetColorB()) << " "
             << entity->GetGravityScale() << " "
             << entity->GetFriction() << " "
             << entity->GetBounciness() << " "
             << std::quoted(entity->GetTexture() ? entity->GetTexture()->GetPath() : "") << " "
             << entity->GetSpriteOffsetX() << " "
             << entity->GetSpriteOffsetY() << " "
             << entity->IsSolid()
             << " " << entity->UseCustomCollider()
             << " " << entity->GetColOffsetX()
             << " " << entity->GetColOffsetY()
             << " " << entity->GetColW()
             << " " << entity->GetColH()
             << " " << entity->UseAutoColliderFromImage()
             << " " << entity->GetSortOrder()
             << " " << static_cast<int>(entity->GetSlopeDirection())
             << "\n";
    }
    m_Tilemap.Save(file);
    file.close();
    std::cout << "Scene saved: " << path << std::endl;
    return true;
}

bool Scene::LoadFromFile(const std::string& path, SDL_Renderer* renderer) {
    std::ifstream file(path);
    if (!file.is_open()) {
        std::cerr << "Failed to load scene: " << path << std::endl;
        return false;
    }

    // Clear current entities
    m_Entities.clear();
    m_SelectedEntity = -1;
    SetBackgroundLayers(nullptr, nullptr);
    m_Tilemap.SetTileset(nullptr, 1);
    m_MovementMode = MovementMode::Free;

    const auto loadTexture = [renderer](const std::string& texturePath) -> std::shared_ptr<Texture> {
        if (texturePath.empty()) return nullptr;
        if (!renderer) {
            std::cerr << "Cannot load scene texture without a renderer: " << texturePath << std::endl;
            return nullptr;
        }
        return TextureManager::Get().Load(renderer, texturePath);
    };

    std::string line;
    while (std::getline(file, line)) {
        if (line.empty()) continue;

        std::istringstream ss(line);
        std::string type;
        ss >> type;

        if (type == "BG") {
            ss >> m_BgR >> m_BgG >> m_BgB;
        }
        else if (type == "MOVEMENT_MODE") {
            int mode = -1;
            if (!(ss >> mode) ||
                (mode != static_cast<int>(MovementMode::Free) &&
                 mode != static_cast<int>(MovementMode::Platformer))) {
                std::cerr << "Invalid movement mode in scene: " << path << std::endl;
            } else {
                m_MovementMode = static_cast<MovementMode>(mode);
            }
        }
        else if (type == "BACKGROUND_LAYERS") {
            std::string backPath;
            std::string frontPath;
            float backFactor = m_BackgroundBackFactor;
            float frontFactor = m_BackgroundFrontFactor;
            ss >> std::quoted(backPath) >> backFactor
               >> std::quoted(frontPath) >> frontFactor;
            SetBackgroundLayers(
                loadTexture(backPath),
                loadTexture(frontPath),
                backFactor,
                frontFactor
            );
        }
        else if (type == "TILESET") {
            std::string tilesetPath;
            int tileSize = m_Tilemap.GetTileSize();
            int tilesPerRow = m_Tilemap.GetTilesPerRow();
            ss >> std::quoted(tilesetPath) >> tileSize >> tilesPerRow;
            if (auto tileset = loadTexture(tilesetPath)) {
                m_Tilemap.SetTileset(tileset, tilesPerRow);
                m_Tilemap.SetTileSize(tileSize);
            }
        }
        else if (type == "ENTITY") {
            float x, y, w, h;
            int shape, r, g, b;
            float gravity, friction, bounciness;
            float spriteOffsetX = 0.0f;
            float spriteOffsetY = 0.0f;
            bool solid = true; // Older scene files had no solid flag and collided by default.
            bool useCustomCollider = false;
            float colliderOffsetX = 0.0f;
            float colliderOffsetY = 0.0f;
            float colliderW = 0.0f;
            float colliderH = 0.0f;
            bool autoColliderFromImage = false;
            bool hasAutoColliderMode = false;
            int sortOrder = 0;
            bool hasSortOrder = false;
            int slopeDirection = static_cast<int>(SlopeDirection::None);
            std::string name;
            std::string texturePath;

            ss >> std::quoted(name) >> x >> y >> w >> h >> shape >> r >> g >> b
               >> gravity >> friction >> bounciness;
            ss >> std::quoted(texturePath);
            ss >> spriteOffsetX >> spriteOffsetY >> solid;
            const bool hasCustomCollider =
                static_cast<bool>(ss >> useCustomCollider
                                     >> colliderOffsetX
                                     >> colliderOffsetY
                                     >> colliderW
                                     >> colliderH);
            if (hasCustomCollider) {
                hasAutoColliderMode = static_cast<bool>(ss >> autoColliderFromImage);
            }
            if (hasAutoColliderMode) {
                hasSortOrder = static_cast<bool>(ss >> sortOrder);
            }
            if (hasSortOrder) {
                ss >> slopeDirection;
            }

            auto entity = std::make_unique<Entity>(x, y, w, h);
            entity->SetName(name);
            entity->SetShape(static_cast<ShapeType>(shape));
            entity->SetColor(static_cast<Uint8>(r), static_cast<Uint8>(g), static_cast<Uint8>(b));
            entity->SetGravityScale(gravity);
            entity->SetFriction(friction);
            entity->SetBounciness(bounciness);
            entity->SetSpriteOffset(spriteOffsetX, spriteOffsetY);
            entity->SetSolid(solid);
            if (hasCustomCollider) {
                entity->SetCollider(colliderOffsetX, colliderOffsetY, colliderW, colliderH);
            }
            if (auto texture = loadTexture(texturePath)) {
                entity->SetTexture(texture);
            }
            if (hasAutoColliderMode) {
                entity->SetAutoColliderFromImage(autoColliderFromImage);
            }
            if (hasCustomCollider) {
                entity->SetUseCustomCollider(useCustomCollider);
            }
            if (hasSortOrder) {
                entity->SetSortOrder(sortOrder);
            }
            if (slopeDirection >= static_cast<int>(SlopeDirection::None) &&
                slopeDirection <= static_cast<int>(SlopeDirection::RisingLeft)) {
                entity->SetSlopeDirection(static_cast<SlopeDirection>(slopeDirection));
            } else {
                std::cerr << "Invalid slope direction in scene: " << path << std::endl;
            }

            m_Entities.push_back(std::move(entity));
        }
        else if (type == "TILEMAP") {
            int w, h, tileSize;
            ss >> w >> h >> tileSize;

            // next line should be TILES ...
            std::string tilesLine;
            if (std::getline(file, tilesLine)) {
                std::istringstream tilesStream(tilesLine);
                std::string tilesTag;
                tilesStream >> tilesTag; // "TILES"

                std::vector<int> tiles;
                int id;
                while (tilesStream >> id) {
                    tiles.push_back(id);
                }

                m_Tilemap.LoadFromValues(w, h, tileSize, tiles);
            }
        }
    }

    file.close();
    if (!m_Entities.empty()) {
        SetPlayerStart(m_Entities[0]->GetX(), m_Entities[0]->GetY());
    }
    std::cout << "Scene loaded: " << path << std::endl;
    return true;
}

int Scene::PickEntityAt(float worldX, float worldY) const {
    for (int i = static_cast<int>(m_Entities.size()) - 1; i >= 0; --i) {
        const Entity* e = m_Entities[i].get();
        if (!e) continue;

        if (worldX >= e->GetX() && worldX <= e->GetX() + e->GetW() &&
            worldY >= e->GetY() && worldY <= e->GetY() + e->GetH()) {
            return i;
        }
    }
    return -1;
}

void Scene::RenderGrid(SDL_Renderer* renderer, float viewW, float viewH) {
    if (!m_SnapToGrid || m_GridSize <= 0.0f) return;

    const float grid = m_GridSize;
    const float camX = m_Camera.GetX();
    const float camY = m_Camera.GetY();

    // Start from first visible grid line
    float startX = std::floor(camX / grid) * grid;
    float startY = std::floor(camY / grid) * grid;

    float endX = camX + viewW;
    float endY = camY + viewH;

    SDL_SetRenderDrawColor(renderer, 80, 80, 90, 100); // soft gray

    // Vertical lines
    for (float x = startX; x <= endX; x += grid) {
        float screenX = x - camX;
        SDL_RenderLine(renderer, screenX, 0.0f, screenX, viewH);
    }

    // Horizontal lines
    for (float y = startY; y <= endY; y += grid) {
        float screenY = y - camY;
        SDL_RenderLine(renderer, 0.0f, screenY, viewW, screenY);
    }
}

void Scene::SetPlayerStart(float x, float y) {
    m_PlayerStartX = x;
    m_PlayerStartY = y;
}

void Scene::ResetPlayerToStart() {
    if (m_Entities.empty()) return;

    m_Entities[0]->SetPosition(m_PlayerStartX, m_PlayerStartY);
    m_Entities[0]->SetVelocity(0.0f, 0.0f);
    m_Win = false;
}

void Scene::ClearWin() {
    m_Win = false;
}

void Scene::SetGoalEntity(int index) {
    if (index >= 0 && index < static_cast<int>(m_Entities.size())) {
        m_GoalEntity = index;
    } else {
        m_GoalEntity = -1;
    }
}

bool Scene::CheckGoalReached() const {
    if (m_GoalEntity < 0 || m_Entities.empty()) return false;
    if (m_GoalEntity >= static_cast<int>(m_Entities.size())) return false;

    const Entity* player = m_Entities[0].get();
    const Entity* goal   = m_Entities[m_GoalEntity].get();
    if (!player || !goal) return false;

    // simple AABB overlap
    const bool overlap =
        player->GetX() < goal->GetX() + goal->GetW() &&
        player->GetX() + player->GetW() > goal->GetX() &&
        player->GetY() < goal->GetY() + goal->GetH() &&
        player->GetY() + player->GetH() > goal->GetY();

    return overlap;
}

void Scene::FindGoalByName() {
    m_GoalEntity = -1;
    for (int i = 0; i < static_cast<int>(m_Entities.size()); ++i) {
        if (m_Entities[i] && m_Entities[i]->GetName() == "Goal") {
            m_GoalEntity = i;
            break;
        }
    }
}