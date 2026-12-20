#include "GameLogic/GameSession.h"
#include "Levels/levelloader.h"
#include "UI/ui.h"
#include <stdlib.h>
#include <string.h>
#include <stdio.h>

#include <raylib.h>
#include <iostream>

#include "runtime_paths.h"
#include "Settings/settings.h"

int TICK = 60;
int FPS = 60;



void default_level();

bool LevelStateUpdate(int idx){
    // gamestate.fileLevels = GetLevelFiles();
    if (idx<0) {
        default_level();
        gamestate.levelIdx = idx;
        return true;
    }
    if (gamestate.fileLevels.empty()) {
        std::cout << "Levels not found, loading default" << std::endl;
        default_level();
        return true;
    }
    else if (idx >= (int)gamestate.fileLevels.size()) {
        return false;
    }
    else {
        gamestate.levelIdx = idx;
        do {
            std::cout << "Loading level " << gamestate.levelIdx+1 << ": " << gamestate.fileLevels[gamestate.levelIdx] << std::endl;
            gamestate.levelReference = LoadLevel( gamestate.fileLevels[gamestate.levelIdx] );
            std::cout << "Level loaded with status " << gamestate.levelReference.errorFlag << std::endl;
            gamestate.levelIdx++;
        } while (gamestate.levelReference.errorFlag && gamestate.levelIdx < (int)gamestate.fileLevels.size());
        if (gamestate.levelReference.errorFlag) {
            gamestate.levelIdx = 0;
            gamestate.fileLevels.clear();
            std::cout << "All levels failed to load" << std::endl;
            default_level();
        }
    }
    return true;
};

bool LoadNextLevel() {
    if (gamestate.levelIdx<0) {gamestate.levelIdx = 0;}
    else if (gamestate.levelIdx < (int)gamestate.fileLevels.size() && LevelStateUpdate(gamestate.levelIdx)){ 
        // if (!gamestate.fileLevels.empty() && gamestate.levelIdx > 0) {
        //     gamestate.levelIdx = gamestate.levelIdx % gamestate.fileLevels.size();
        // }
        ReloadLevel();
        return true;
    }
    gamestate.levelIdx = 0;
    return false;
}

int currentpage = 0;
int onpagecount = 7;
std::vector<UI::Button> MainMenuLevelsList;
std::vector<UI::Element*> MainMenuUI;
    
std::vector<UI::Element*> GameMenuUI;

void LevelsListUpdate() {
    gamestate.fileLevels = GetLevelFiles();
    if (!gamestate.fileLevels.empty()) {
        currentpage = currentpage % ((gamestate.fileLevels.size()-1)/onpagecount + 1);
    } else currentpage = 0;
    float padding = 0.15;
    float spacing = 0.03;
    float bsize = (1 - 2*padding)/(onpagecount);
    MainMenuLevelsList.clear();
    for (int i = currentpage*onpagecount;
        i < currentpage*onpagecount + std::min(onpagecount, (int)gamestate.fileLevels.size()-currentpage*onpagecount);
        i++) 
    {
        std::string name = gamestate.fileLevels[i];
        if (name.find('/') != std::string::npos) {
            name = name.substr(name.find_last_of('/')+1);
        }
        
        UI::Button b = UI::Button(
                Vector2{padding, padding + (i-currentpage*onpagecount)*(bsize)},
                Vector2{0.5f, bsize-spacing},
                [](int){},
                name,
                RED, GRAY);
        b.padding.x = 0.03;
        b.padding.y = 0.13;
        MainMenuLevelsList.push_back(b);
    }
};

static bool quit = false;
static bool returnToMenu = false;
static bool restart = false;
int main(int argc, char** argv) {
    LoadSettings(gamestate);

    MManager::reservePages(8);
    MManager::reservePages(8);

    SetWindowState(FLAG_WINDOW_HIGHDPI); 
    SetWindowState(FLAG_MSAA_4X_HINT);
    SetWindowState(FLAG_VSYNC_HINT); 
    SetWindowState(FLAG_WINDOW_ALWAYS_RUN); 
    // SetWindowState(FLAG_WINDOW_TRANSPARENT); 
    InitWindow(gamestate.WinX, gamestate.WinY, "Coldline Samara");
    SetWindowState(FLAG_WINDOW_RESIZABLE);
    // SetWindowState(FLAG_WINDOW_UNDECORATED); 

    if (gamestate.fullscreen) ToggleFullscreen();
    SetExitKey(KEY_F4);
    SetTargetFPS(FPS);


    TM::LoadT(RuntimePath("assets/pistol.png").c_str(), TM::TPistol);
    TM::LoadT(RuntimePath("assets/rifle.png").c_str(), TM::TRifle);
    TM::LoadT(RuntimePath("assets/shotgun.png").c_str(), TM::TShotgun);
    
    
    // 2----1
    // |    |
    // 4----3
    MManager::printPageInfo();

    GameSession session;
    LevelsListUpdate();

    UI::Button q(Vector2{0.7f,0.1f}, Vector2{0.1f,0.1f},
        [] (int click) {quit = true;},
        std::string("QUIT"), GREEN, GRAY);
    MainMenuUI.push_back(&q);

    UI::Button d(Vector2{0.7f,0.3f}, Vector2{0.25f,0.12f},
        [] (int click) {
            UDLevel();
            if (LevelStateUpdate(-1)) {ReloadLevel(); gamestate.gamestep = GAME;}
        },
        std::string("DEFAULT\n\n\nLEVEL"), GREEN, GRAY);
    MainMenuUI.push_back(&d);


    UI::Button bp = UI::Button(Vector2{0.15f,0.05f}, Vector2{0.05f,0.05f},
        [] (int) {currentpage++; LevelsListUpdate();},
        std::string("+") , GREEN, GRAY);
    MainMenuUI.push_back(&bp);

    UI::Button bm = UI::Button(Vector2{0.22f,0.05f}, Vector2{0.05f,0.05f},
        [] (int) {currentpage--; LevelsListUpdate();},
        std::string("-") , GREEN, GRAY);
    MainMenuUI.push_back(&bm);



    UI::Button men = UI::Button(Vector2{0.05f,0.8f}, Vector2{0.12f,0.1f},
        [] (int) {returnToMenu = true;},
        std::string("MENU") , GREEN, GRAY);
    GameMenuUI.push_back(&men);

    UI::Button rest = UI::Button(Vector2{0.05f,0.65f}, Vector2{0.2f,0.1f},
        [] (int) {restart = true;},
        std::string("RESTART") , GREEN, GRAY);
    GameMenuUI.push_back(&rest);

    while (!WindowShouldClose() && !quit) {
        if (IsKeyPressed(KEY_F11)) {
            gamestate.fullscreen = !gamestate.fullscreen;
            ToggleFullscreen();
        }
        switch (gamestate.gamestep) {
            case MAIN_MENU: {
                gamestate.WinXf = gamestate.WinX = GetScreenWidth();
                gamestate.WinYf = gamestate.WinY = GetScreenHeight();

                bool clicked = false;
                Point clickpoint;
                if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
                    clicked = true;
                    clickpoint = GetMousePosition();
                    clickpoint.x /= gamestate.WinX;
                    clickpoint.y /= gamestate.WinY;
                }
                
                if (IsKeyDown(KEY_D) && IsKeyDown(KEY_L) && IsKeyDown(KEY_T)) {
                    UDLevel();
                    if (LevelStateUpdate(-1)) {
                        ReloadLevel();
                        gamestate.gamestep = GAME;
                        continue;
                    }
                }

                BeginDrawing();
                ClearBackground({25,25,25,150});
                for (auto elem: MainMenuUI) {
                    elem->update();
                    if (clicked) {
                        if ((clickpoint.x >= elem->position.x && clickpoint.x <= elem->position.x + elem->box.x)
                        && (clickpoint.y >= elem->position.y && clickpoint.y <= elem->position.y + elem->box.y)) {
                            elem->click();
                        }
                    }
                    elem->draw(gamestate.WinX, gamestate.WinY);
                }

                int listidx = 0;
                for (auto &but: MainMenuLevelsList) {
                    but.update();
                    if (clicked) {
                        if ((clickpoint.x >= but.position.x && clickpoint.x <= but.position.x + but.box.x)
                        && (clickpoint.y >= but.position.y && clickpoint.y <= but.position.y + but.box.y)) {
                            but.click();
                            // std::thread LoadThread( [&]() {
                                if (LevelStateUpdate(listidx + currentpage*onpagecount)) {
                                    ReloadLevel();
                                    gamestate.gamestep = GAME;
                                    
                                }
                            // });
                        }
                    }
                    but.draw(gamestate.WinX, gamestate.WinY);
                    listidx++;
                }
                char textbuff[16];
                snprintf(textbuff, 16, "Page %d/%d", currentpage+1, (int)(((int)gamestate.fileLevels.size()-1)/onpagecount + 1));
                DrawText(textbuff, gamestate.WinX*0.06, gamestate.WinY*0.05, 22, GREEN);

                EndDrawing();
            } break;
            case GAME: {
                if (IsKeyPressed(KEY_M) || returnToMenu) {
                    returnToMenu = false;
                    session.stop();
                    UDLevel();
                    gamestate.gamestep = MAIN_MENU;
                    currentpage = 0;
                    LevelsListUpdate();
                    continue;
                }

                if (IsKeyPressed(KEY_N)) {
                    session.stop();
                    UDLevel();
                    if (!LoadNextLevel()) {
                        gamestate.gamestep = MAIN_MENU;
                        currentpage = 0;
                        LevelsListUpdate();
                        continue;
                    }
                } else if (IsKeyPressed(KEY_R) || restart) {
                    restart = false;
                    session.stop();
                    ReloadLevel();
                }
                session.start();
                session.readInput();
                session.handleWindowControls();

                BeginDrawing();
                const auto& scene = session.draw();
                if (scene.paused) {
                    bool clicked = false;
                    Point clickpoint;
                    if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
                        clicked = true;
                        clickpoint = GetMousePosition();
                        clickpoint.x /= scene.width;
                        clickpoint.y /= scene.height;

                    }
                    for (auto elem: GameMenuUI) {
                        elem->update();
                        if (clicked) {
                            if ((clickpoint.x >= elem->position.x && clickpoint.x <= elem->position.x + elem->box.x)
                            && (clickpoint.y >= elem->position.y && clickpoint.y <= elem->position.y + elem->box.y)) {
                                elem->click();
                                
                            }
                        }
                        elem->draw(scene.width, scene.height);
                    }
                }

                
                EndDrawing();
            } break;
        }
    }
    session.stop();
    UDLevel();
    TextureManager::UnloadT();
    CloseWindow();

    MManager::printPageInfo();
    MManager::releasePages();

    std::cout << "Finished succesfully" << std::endl;
    return 0;
}






void default_level() {
    gamestate.levelReference.clear();
    // gamestate.currentLevel.clear();

    gamestate.levelReference = Level();
    // gamestate.currentLevel = Level();

    gamestate.levelReference.errorFlag = false;
    gamestate.levelReference.MapX = 1000;
    gamestate.levelReference.MapY = 800;
    gamestate.levelReference.MapXf = gamestate.levelReference.MapX;
    gamestate.levelReference.MapYf = gamestate.levelReference.MapY;
    gamestate.levelReference.name = "Default";

    ConnectedPoint cp;

    //0
    cp.x = 40;
    cp.y = 40;
    cp.connections = {1, 2};
    gamestate.levelReference.MapPoints.push_back(cp);

    //1
    cp.x = 200;
    cp.y = 50;
    cp.connections = {0, 4, 5};
    gamestate.levelReference.MapPoints.push_back(cp);

    //2
    cp.x = 40;
    cp.y = 100;
    cp.connections = {0, 3};
    gamestate.levelReference.MapPoints.push_back(cp);

    //3
    cp.x = 140;
    cp.y = 140;
    cp.connections = {2, 4, 5};
    gamestate.levelReference.MapPoints.push_back(cp);
    
    //4
    cp.x = 250;
    cp.y = 250;
    cp.connections = {1, 3, 6};
    gamestate.levelReference.MapPoints.push_back(cp);

    //5
    cp.x = 300;
    cp.y = 140;
    cp.connections = {1, 3, 6};
    gamestate.levelReference.MapPoints.push_back(cp);

    //6
    cp.x = 500;
    cp.y = 500;
    cp.connections = {4, 5};
    gamestate.levelReference.MapPoints.push_back(cp);
    
    Player *p = NEW(Player) Player({500, 400}, {10, 20});
    gamestate.levelReference.objects.push_back(p);


    Wall *w;

    // w = NEW(Wall) Wall({ 
    //     {gamestate.levelReference.MapXf, 0}, 
    //     {0, 0},
    //     {gamestate.levelReference.MapXf, 10}, 
    //     {0, 10} });
    // gamestate.levelReference.objects.push_back(w);

    w = NEW(Wall) Wall({ 
        {gamestate.levelReference.MapXf, gamestate.levelReference.MapYf-10}, 
        {0, gamestate.levelReference.MapYf-10},
        {gamestate.levelReference.MapXf, gamestate.levelReference.MapYf}, 
        {0, gamestate.levelReference.MapYf} });
    gamestate.levelReference.objects.push_back(w);


    w = NEW(Wall) Wall({ 
        {10, 0}, 
        {0, 0},
        {10, gamestate.levelReference.MapYf}, 
        {0, gamestate.levelReference.MapYf} });
    gamestate.levelReference.objects.push_back(w);

    w = NEW(Wall) Wall({ 
        {gamestate.levelReference.MapXf, 0}, 
        {gamestate.levelReference.MapXf-10, 0},
        {gamestate.levelReference.MapXf, gamestate.levelReference.MapYf}, 
        {gamestate.levelReference.MapXf-10, gamestate.levelReference.MapYf} });
    gamestate.levelReference.objects.push_back(w);


    Enemy *en = NEW(Enemy) Enemy({200, 600}, {10, 20}, { 4, 1, 0, 2});
    en->direction = {-1, 0};
    gamestate.levelReference.objects.push_back(en);

    Pistol* pis = NEW(Pistol) Pistol({600, 200}, {{10,-5}, {-10,-5}, {10,5}, {-10,5}}, false);
    gamestate.levelReference.objects.push_back(pis);
    pis->extrarounds = 0;
    {int idx = gamestate.levelReference.objects.size()-1;
    en->selfitem = idx;}

    Rifle* rif = NEW(Rifle) Rifle({600, 200}, {Vector2{30,-15}, Vector2{-30,-15}, Vector2{30,15}, Vector2{-30,15}}, true);
    gamestate.levelReference.objects.push_back(rif);

    // en = NEW(Enemy) Enemy({600, 400}, {10, 20});
    // en->direction = {-1, 0};
    // en->selfway = {6, 1, 3};
    // gamestate.levelReference.objects.push_back(en);
    
    Mirror *dr = NEW(Mirror) Mirror({{500, 700}, {495, 700}, {550, 750}, {545, 750}, }, {-1, 1});
    gamestate.levelReference.objects.push_back(dr);


    // gamestate.levelReference = LoadLevel("text.level");
    // ReloadLevel();
    // ReloadLevel();
    gamestate.levelReference.cheats.invisible = true;

    // gamestate.levelReference = LoadLevel("levels/l1.lvl");
}