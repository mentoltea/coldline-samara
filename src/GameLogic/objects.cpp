#include "game.h"
#include "effects.h"

Item::Item() {
    active = true;
    collidable = false;
    visible = true;
    opaque = true;
    reflects = false;
    gentype = ITEM;
}


Firearm::Firearm(Point position, Poly body, bool onFloor) {
    this->position = position;
    this->onFloor = onFloor;
    this->body = body;
    visible = onFloor;
    subgentype = FIREARM;
    selftexture = NULL;
}
Firearm::~Firearm() = default;
void Firearm::update() {
    if (onFloor) {
        reloading_tick = 0;
        return;
    }
    if (reloading) {
        if (reloading_tick > (TICK)) {
            int transferrounds = maxrounds-rounds < extrarounds ? maxrounds-rounds : extrarounds;
            extrarounds -= transferrounds;
            rounds += transferrounds;

            reloading = false;
        }
        reloading_tick++;
    }
    if (delay_tick<0) delay_tick=0;
    else if (delay_tick>0) delay_tick--;
}
bool Firearm::usable() {
    return (rounds + extrarounds > 0);
}
void Firearm::use(Entity* user) {
    if (!usable()) return;
    if (rounds>0) {
        if (delay_tick<=0) {
            Point startpoint = user->position;
            float angle = atan2(user->direction.y, user->direction.x);
            angle += maxdeclining * (2*randf() - 1) * PI / 180;
            Vector2 direction = {cosf(angle), sinf(angle)};

            startpoint.x += direction.x *(user->hitCircleSize+bulletsize+1);
            startpoint.y += direction.y *(user->hitCircleSize+bulletsize+1);

            Projectile* newobj = NEW(Bullet) Bullet(startpoint, 50*direction, bulletsize);
            gamestate.currentLevel.projects.push_front(newobj);

            rounds--;
            delay_tick = TICK*delay;
        }
    } else if (!reloading) {
        reloading = true;
        reloading_tick = 0;
    }
}

bool Firearm::intersects(const Point& p) {
    return CheckCollisionPointTriangle(p, position + body.p1, position + body.p2, position + body.p3) 
    || CheckCollisionPointTriangle(p, position + body.p3, position + body.p2, position + body.p4);
}

Pistol::Pistol(Point position, Poly body, bool onFloor): Firearm(position, body, onFloor) {
    rounds = 7;
    maxrounds = 7;
    extrarounds = 35;
    bulletsize = 3;
    delay = 0.5;
    maxdeclining = 6;
    usageDistance = 480;
    type = PISTOL;
    selfcolor = {80, 140, 190, 250};
    selftexture = TM::GetT(TM::TPistol);
}
Pistol::~Pistol() = default;

Rifle::Rifle(Point position, Poly body, bool onFloor): Firearm(position, body, onFloor) {
    rounds = 30;
    maxrounds = 30;
    extrarounds = 90;
    bulletsize = 2;
    delay_tick = 0;
    delay = 0.1;
    maxdeclining = 9;
    usageDistance = 630;
    type = RIFLE;
    selfcolor = {140, 100, 130, 250};
    selftexture = TM::GetT(TM::TRifle);
}
Rifle::~Rifle() = default;

Shotgun::Shotgun(Point position, Poly body, bool onFloor): Firearm(position, body, onFloor) {
    rounds = 1;
    maxrounds = 1;
    extrarounds = 5;
    bulletsize = 3;
    delay = 1;
    maxdeclining = 8;
    usageDistance = 400;
    type = SHOTGUN;
    selfcolor = {150, 150, 20, 250};
    selftexture = TM::GetT(TM::TShotgun);
}
Shotgun::~Shotgun() = default;

void Shotgun::use(Entity* user) {
    if (!usable()) return;
    if (rounds>0) {
        if (delay_tick<=0) {
            Point userpoint = user->position;
            float anglebetweenrad = anglebetween*PI/180;
            float angle = atan2(user->direction.y, user->direction.x);
            for (int i=0; i<bulletcount; i++) {
                Point startpoint = userpoint;

                float curangle = angle + anglebetweenrad*((float)i-(float)(bulletcount-1)/2);
                curangle += maxdeclining * (2*randf() - 1) * PI / 180;
                Vector2 direction = {cosf(curangle), sinf(curangle)};

                startpoint.x += direction.x *(user->hitCircleSize+bulletsize+1);
                startpoint.y += direction.y *(user->hitCircleSize+bulletsize+1);

                Projectile* newobj = NEW(Bullet) Bullet(startpoint, 50*direction, bulletsize);
                gamestate.currentLevel.projects.push_front(newobj);
            }
            rounds--;
            delay_tick = TICK*delay;
        }
    } else if (!reloading) {
        reloading = true;
        reloading_tick = 0;
    }
}

Entity::Entity() {
    active = true;
    collidable = true;
    visible = true;
    opaque = false;
    reflects = false;
    gentype = ENTITY;
}

bool Entity::intersectsCircle(const Point& circle, float radius, Point& intersection) {
    float dx = position.x - circle.x;
    float dy = position.y - circle.y;
    float sumrad = radius + hitCircleSize;
    float diffrad = radius - hitCircleSize;
    diffrad = diffrad<0? -diffrad : diffrad;

    if (dx*dx + dy*dy > sumrad*sumrad) return false;
    if (dx*dx + dy*dy < diffrad) return false;
    
    return true;
}

void Entity::pickItem() {
    auto itemnear = nearestItem(position);
    dropItem();
    if (std::get<0>(itemnear)) {
        if (std::get<2>(itemnear) < 2*hitCircleSize) {
            (std::get<0>(itemnear))->onFloor = false;
            (std::get<0>(itemnear))->visible = false;
            selfitem = std::get<1>(itemnear);
        }
    }
}

void Entity::dropItem() {
    if (selfitem==-1) return;
    Item* item = (Item*)gamestate.currentLevel.objects[selfitem];
    float dx = hitCircleSize*(2*randf()-1);
    float dy = hitCircleSize*(2*randf()-1);
    
    item->position = position + Vector2{dx, dy};
    item->onFloor = true;
    item->visible = true;

    selfitem = -1;
}

Projectile::Projectile() {
    active = true;
    collidable = true;
    visible = true;
    opaque = false;
    reflects = false;
    gentype = PROJECTILE;
    finished = false;
}

Punch::Punch(Point position, float radius, int tickdur, Entity* ignore) {
    this->position = position;
    this->direction = {0,0};
    this->hitCircleSize = radius;

    type = PROJECTILE;
    this->tickdurancy = tickdur;
    this->ignore = ignore;
}
Punch::~Punch() = default;
void Punch::update() {
    Object* collision = collideCircle(ignore, position, hitCircleSize, direction);

    if (collision) {
        switch (collision->gentype) {
            case ENTITY: {
                Entity* en = (Entity*) collision;
                en->hp -= 1;
                if (en->hp<=0) {
                    en->projectilecallback(this);
                }
                // en->position = en->position - (position - en->position)*2/3;
                en->move = en->move - (position - en->position)*2/3;
                if (en->type==ENEMY) {
                    ((Enemy*)en)->shocked = true;
                    ((Enemy*)en)->shocktick = 0;
                }
            } break;
            
            default:
                break;
        }
        active = false;
        visible = false;
        onDestroy();
    }

    tick++;
    if (tick>tickdurancy) finished = true;
}
bool Punch::intersects(const Point& p) {
    float dx = p.x - position.x;
    float dy = p.y - position.y;
    if (dx*dx + dy*dy < hitCircleSize*hitCircleSize) return true;
    return false;
}
bool Punch::intersectsCircle(const Point& circle, float radius, Point& intersection) {
    float dx = position.x - circle.x;
    float dy = position.y - circle.y;
    float sumrad = radius + hitCircleSize;
    float diffrad = radius - hitCircleSize;
    diffrad = diffrad<0? -diffrad : diffrad;

    if (dx*dx + dy*dy > sumrad*sumrad) return false;
    
    return true;
}
void Punch::collidecallback(Entity* obj, const Point& point, const Vector2& direction) {}
void Punch::projectilecallback(Projectile* proj) {}
void Punch::onDestroy() {
    finished = true;
}


Bullet::Bullet(Point position, Vector2 direction, float radius) {
    this->position = position;
    this->direction = direction;
    this->hitCircleSize = radius;
    type = BULLET;
}
Bullet::~Bullet() = default;
void Bullet::update() {
    Object* collision;
    float totalx = 0;
    float totaly = 0;

    while (totalx < absf(direction.x) || totaly < absf(direction.y)) {
        position.x += direction.x/10;
        position.y += direction.y/10;
        totalx += absf(direction.x/10);
        totaly += absf(direction.y/10);

        collision = collideCircle(this, position, hitCircleSize, direction);
        if (collision) {
            collision->projectilecallback(this);
            active = false;
            visible = false;
            onDestroy();
            break;
        }
    }
}
bool Bullet::intersects(const Point& p) {
    float dx = p.x - position.x;
    float dy = p.y - position.y;
    if (dx*dx + dy*dy < hitCircleSize*hitCircleSize) return true;
    return false;
}
bool Bullet::intersectsCircle(const Point& circle, float radius, Point& intersection) {
    float dx = position.x - circle.x;
    float dy = position.y - circle.y;
    float sumrad = radius + hitCircleSize;
    float diffrad = radius - hitCircleSize;
    diffrad = diffrad<0? -diffrad : diffrad;

    if (dx*dx + dy*dy > sumrad*sumrad) return false;
    if (dx*dx + dy*dy < diffrad) return false;
    
    return true;
}
void Bullet::collidecallback(Entity* obj, const Point& point, const Vector2& direction) {
    obj->projectilecallback(this);
    active = false;
    visible = false;
    onDestroy();
}
void Bullet::projectilecallback(Projectile* proj) {
    // Two bullets met
    onDestroy();
}
void Bullet::onDestroy() {
    finished = true;
}



Obtacle::Obtacle() {
    active = true;
    collidable = true;
    visible = true;
    gentype = OBTACLE;
}
void Obtacle::collidecallback(Entity* obj, const Point& point, const Vector2& direction) {}
void Obtacle::projectilecallback(Projectile* proj) {
}



Mirror::Mirror(Poly b, Vector2 n) {
    opaque = false;
    type = MIRROR;
    reflects = true;

    float nl = sqrtf(n.x*n.x + n.y*n.y);
    normal = {n.x/nl, n.y/nl};
    body = b;
}

Mirror::Mirror(Point start, Point end, float halfwidth) {
    opaque = false;
    type = MIRROR;
    reflects = true;

    Vector2 n = {end.y - start.y, start.x - end.x};
    float nl = sqrtf(n.x*n.x + n.y*n.y);
    normal = {n.x/nl, n.y/nl};
    
    // 2 -- 1
    // |    |
    // 4 -- 3
    if (start.y > end.y) {
        Point temp = end;
        end = start;
        start = temp;
    } 
    body = {Point({start.x + halfwidth, start.y}), Point({start.x - halfwidth, start.y + halfwidth}), Point({end.x+halfwidth, end.y}), Point({end.x - halfwidth, end.y + halfwidth})};
}

Mirror::~Mirror() = default;

bool Mirror::intersects(const Point& p) {
    return CheckCollisionPointTriangle(p, body.p1, body.p2, body.p3) || CheckCollisionPointTriangle(p, body.p3, body.p2, body.p4);
}
bool Mirror::intersectsCircle(const Point& circle, float radius, Point& intersection) {
    return lineCircleIntersection(body.p1, body.p2, circle, radius, intersection)
        || lineCircleIntersection(body.p2, body.p4, circle, radius, intersection)
        || lineCircleIntersection(body.p4, body.p3, circle, radius, intersection)
        || lineCircleIntersection(body.p3, body.p1, circle, radius, intersection);
}
void Mirror::projectilecallback(Projectile* proj) {
    active = false;
    collidable = false;
    visible = false;
    
    float l = sqrtf(proj->direction.x*proj->direction.x + proj->direction.y*proj->direction.y);
    Vector2 dir = normal*l/2 + proj->direction;
    dir = dir * 25;

    Effect* ef = NEW(Effect_Glassbreak) Effect_Glassbreak(proj->position, dir, 8);
    gamestate.currentLevel.effects.push_front(ef);
}


Wall::Wall(Poly b) {
    opaque = false;
    reflects = false;
    type = WALL;

    body = b;
}
Wall::Wall(Point start, Point end, float halfwidth) {
    opaque = false;
    reflects = false;
    type = WALL;

    if (start.y > end.y) {
        Point temp = end;
        end = start;
        start = temp;
    } 
    // body = {start, Point({start.x - halfwidth, start.y + halfwidth}), end, Point({end.x - halfwidth, end.y + halfwidth})};
    body = {Point({start.x + halfwidth, start.y}), 
    Point({start.x - halfwidth, start.y + halfwidth}), 
    Point({end.x + halfwidth, end.y}), 
    Point({end.x - halfwidth, end.y + halfwidth})};
}

Wall::~Wall() = default;

bool Wall::intersects(const Point& p)  {
    return CheckCollisionPointTriangle(p, body.p1, body.p2, body.p3) || CheckCollisionPointTriangle(p, body.p3, body.p2, body.p4);
}
bool Wall::intersectsCircle(const Point& circle, float radius, Point& intersection) {
    return lineCircleIntersection(body.p1, body.p2, circle, radius, intersection)
        || lineCircleIntersection(body.p2, body.p4, circle, radius, intersection)
        || lineCircleIntersection(body.p4, body.p3, circle, radius, intersection)
        || lineCircleIntersection(body.p3, body.p1, circle, radius, intersection);
}
void Wall::projectilecallback(Projectile* proj) {

}

TextSegment::TextSegment(Poly b, std::string text, int fontsize): Wall(b) {
    snprintf(this->text, 64, text.c_str());
    this->fontsize = fontsize;
    opaque = false;
    reflects = false;
    type = TEXTSEGMENT;
}
TextSegment::~TextSegment() = default;




Door::Door(float minangle, float maxangle, float angle, Point origin, Vector2 hitboxsize, Vector2 drawsize) {
    opaque = false;
    reflects = false;
    type = DOOR;

    this->maxangle = maxangle;
    this->minangle = minangle;
    this->angle = angle;
    this->origin = origin;
    float hl = sqrtf(hitboxsize.x*hitboxsize.x + hitboxsize.y*hitboxsize.y);
    this->hitboxsize = hl;
    this->hitSizeAngle = acos(hitboxsize.x/hl);
    float sl = sqrtf(drawsize.x*drawsize.x + drawsize.y*drawsize.y);
    dirSizeAngle = acosf(drawsize.x/sl);
    this->drawsize = sl;
    this->posoriginsize = this->hitboxsize/2;
    update();
}
Door::Door(float minangle, float maxangle, float angle, Point origin, Point start, Point end, float halfwidth) {
    opaque = false;
    reflects = false;
    type = DOOR;

    this->maxangle = maxangle;
    this->minangle = minangle;
    this->angle = angle;
    this->origin = origin;

    Vector2 hitboxsize = Point({end.x+halfwidth, end.y + halfwidth}) - (end + start)/2;
    float hl = sqrtf(hitboxsize.x*hitboxsize.x + hitboxsize.y*hitboxsize.y);
    this->hitboxsize = hl;
    this->hitSizeAngle = acos(hitboxsize.x/hl);
    
    Vector2 drawsize = hitboxsize;
    float sl = sqrtf(drawsize.x*drawsize.x + drawsize.y*drawsize.y);
    dirSizeAngle = acosf(drawsize.x/sl);
    this->drawsize = sl;
    this->posoriginsize = this->hitboxsize/2;
    update();
}

Door::~Door() = default;

void Door::update() {
    angle += anglevel;
    anglevel *= koef;
    while (angle >= 360) {
        angle -= 360;
    }
    while (angle <= -360) {
        angle += 360;
    }

    if (angle>maxangle || angle < minangle) {
        angle -= anglevel;
        anglevel *= -koef;
        if (angle > maxangle) angle-=0.5;
        else angle+=0.5;
    }
    anglerad = PI*angle/180;

    normal = {-sinf(anglerad), cosf(anglerad)};

    position = {origin.x + hitboxsize*cosf(anglerad), origin.y + hitboxsize*sinf(anglerad)};
    body.p1 = {position.x + hitboxsize * cosf(anglerad - hitSizeAngle), position.y + hitboxsize * sinf(anglerad - hitSizeAngle)};
    body.p2 = {position.x + hitboxsize * cosf(anglerad + hitSizeAngle), position.y + hitboxsize * sinf(anglerad + hitSizeAngle)};
    body.p3 = {position.x + hitboxsize * cosf(PI + anglerad + hitSizeAngle), position.y + hitboxsize * sinf(PI + anglerad + hitSizeAngle)};
    body.p4 = {position.x + hitboxsize * cosf(PI + anglerad - hitSizeAngle), position.y + hitboxsize * sinf(PI + anglerad - hitSizeAngle)};
}
bool Door::intersects(const Point& p) {
    return CheckCollisionPointTriangle(p, body.p1, body.p2, body.p3) || CheckCollisionPointTriangle(p, body.p3, body.p2, body.p4);
}
bool Door::intersectsCircle(const Point& circle, float radius, Point& intersection) {
    return lineCircleIntersection(body.p1, body.p2, circle, radius, intersection)
        || lineCircleIntersection(body.p2, body.p4, circle, radius, intersection)
        || lineCircleIntersection(body.p4, body.p3, circle, radius, intersection)
        || lineCircleIntersection(body.p3, body.p1, circle, radius, intersection);
}
void Door::collidecallback(Entity* obj, const Point& point, const Vector2& direction) {
    // float dl = sqrtf(direction.x*direction.x + direction.y*direction.y);
    // if (dl==0) {
    //     anglevel = -anglevel;
    //     return;
    // }
    float dot = (normal.x*direction.x + normal.y*direction.y);
    anglevel += (dot*3 - anglevel)/2;
    obj->move.x -= direction.x/3;
    obj->move.y -= direction.y/3;
    // obj->position.x -= direction.x/3 + 1;
    // obj->position.y -= direction.y/3 + 1;
}


Player::Player(Point pos, Vector2 size) {
    position = pos;
    float sl = sqrtf(size.x*size.x + size.y*size.y);
    hitCircleSize = sl*0.95;
    dirSizeAngle = acosf(size.x/sl);
    this->size = sl;
    type = PLAYER;
    
    speed = 1.15;
    hp = 1;


    updateBody();
}
void Player::updateBody() {
    p1 = {position.x + size * cosf(angleRad - dirSizeAngle), position.y + size * sinf(angleRad - dirSizeAngle)};
    p2 = {position.x + size * cosf(angleRad + dirSizeAngle), position.y + size * sinf(angleRad + dirSizeAngle)};
    p3 = {position.x + size * cosf(PI + angleRad + dirSizeAngle), position.y + size * sinf(PI + angleRad + dirSizeAngle)};
    p4 = {position.x + size * cosf(PI + angleRad - dirSizeAngle), position.y + size * sinf(PI + angleRad - dirSizeAngle)};
}

Player::~Player() = default;

void Player::update()  {
    if (!alive) {
        selfcolor = GRAY;
        collidable = false;
        opaque = true;
        return;
    }
    Object* collision;
    position.x += move.x*speed;
    if ((collision= collideCircle(this, position, hitCircleSize, move))) {
        if (collision->gentype == OBTACLE) move.x *= 1.1;
        position.x -= move.x*speed;
    }
    position.y += move.y*speed;
    if ((collision= collideCircle(this, position, hitCircleSize, move))) {
        if (collision->gentype == OBTACLE) move.y *= 1.1;
        position.y -= move.y*speed;
    }
    direction = aimTarget - position;
    const float length = sqrtf(direction.x * direction.x + direction.y * direction.y);
    if (length > 0) direction = direction / length;
    angleRad = atan2f(direction.y, direction.x);
    angle = angleRad * 180 / PI;
    updateBody();
    
    if (use_item) {
        if (selfitem != -1) {
            Item* item = (Item*)gamestate.currentLevel.objects[selfitem];
            item->use(this);
        }
        else {
            if (!punching && punchtick > punchcooldown*TICK) {
                punching=true;
                punched=false;
                punchtick=0;
            }
        }
        use_item = false;
    }

    if (punching) {
        if (!punched) {
            Punch* p = NEW(Punch) Punch(position+direction*hitCircleSize, 
                punchsizeProcent*hitCircleSize,
                punchdurance*TICK,
                this);
            gamestate.currentLevel.projects.push_front(p);
            punched = true;
        }
        punchtick++;
        if (punchtick > TICK*punchdurance) {
            punching = false;
            punchtick=0;
        }
    }
    if (!punching && punchtick <= punchcooldown*TICK) punchtick++;

}
bool Player::intersects(const Point& p)  {
    // return CheckCollisionPointPoly(p, (Vector2*)&body, 4);
    if (gamestate.currentLevel.cheats.invisible) return false;
    return CheckCollisionPointTriangle(p, p1, p2, p3) || CheckCollisionPointTriangle(p, p3, p2, p4);
}
void Player::collidecallback(Entity* obj, const Point& point, const Vector2& direction)  {
}
void Player::projectilecallback(Projectile* proj) {
    alive = false;
}

void EnemyBehaviour::update(Enemy* self) {
    if (self->see_player || warned) {
        if (!see_player_way_updated && !warned) {

            near = gamestate.currentLevel.nearPoint(self->position);
            auto playernear = gamestate.currentLevel.nearPoint(gamestate.currentLevel.player->position);
            if (std::get<1>(near) == std::get<1>(playernear)) {
                while (!currentway.empty()) {
                    currentway.pop();
                }
                self->target = gamestate.currentLevel.player->position;
            }
            else {
                currentway = gamestate.currentLevel.way(std::get<1>(near), std::get<1>(playernear));
            }
            see_player_way_updated = true;
            warned = true;
            lost = false;
            tick_warned = 1;
            self->chase_target = true;
            self->turn_target = true;
        } else {
            see_player_way_updated = false;
        }

        if (self->see_player && self->selfitem!=-1) {
            Item* itm = (Item*) gamestate.currentLevel.objects[self->selfitem];
            if (itm->usageDistance > distance(self->position, gamestate.currentLevel.player->position)) {
                self->use_item = true;
                self->target = gamestate.currentLevel.player->position;
                self->chase_target = false;
                self->turn_target = true;
                tick_warned = 1;
                return;
            }   
        }

        self->chase_target = true;
        self->turn_target = true;
        if (!currentway.empty()) {
            self->target = gamestate.currentLevel.MapPoints[currentway.top()]; 
            // std::cout << currentway.size() << std::endl;
    
            if (distance(self->target, self->position) < self->hitCircleSize*3/5) {
                currentway.pop();
                if (currentway.empty() && (self->see_player)) {
                    near = gamestate.currentLevel.nearPoint(self->position);
                    auto playernear = gamestate.currentLevel.nearPoint(gamestate.currentLevel.player->position);
                    currentway = gamestate.currentLevel.way(std::get<1>(near), std::get<1>(playernear));
                    currentway.pop();
                    if (!currentway.empty()) self->target = gamestate.currentLevel.MapPoints[currentway.top()];
                    else self->target = gamestate.currentLevel.player->position;
                }
            }
        } else {
            if (self->see_player) {
                self->chase_target = true;
                self->turn_target = true;
                self->target = gamestate.currentLevel.player->position;
                lost = false;
                // if (self->selfitem!=-1) {
                //     Item* itm = (Item*) gamestate.currentLevel.objects[self->selfitem];
                //     if (itm->usageDistance > distance(self->target, self->position)) {
                //         self->use_item = true;
                //     }
                // }
                // else 
                if (!self->punching && distance(self->target, self->position + self->direction*self->hitCircleSize) <
                    (gamestate.currentLevel.player->hitCircleSize + self->hitCircleSize*self->punchsizeProcent)*1.5 ) {
                    self->use_item = true;
                    // std::cout << "here" << std::endl;
                }
            }
            else {
                if (distance(self->target, self->position) < self->hitCircleSize*7/5) {
                    if (!lost) {
                        lost = true;
                        tick_lost = 1;
                        self->chase_target = false;
                        self->turn_target = false;
                    }  
                }
                else {
                    near = gamestate.currentLevel.nearPoint(self->position);
                    auto lastplayer = gamestate.currentLevel.nearPoint(self->target);
                    currentway = gamestate.currentLevel.way(std::get<1>(near), std::get<1>(lastplayer));
                    currentway.pop();
                    if (!currentway.empty()) self->target = gamestate.currentLevel.MapPoints[currentway.top()];
                }
            }
        }

        if (lost) {
            tick_lost++;
            if (tick_lost>5*TICK) {
                warned = false;
            }
        }
        tick_warned++;
        if (tick_warned > 5*TICK && !self->see_player) warned=false; 
    } 
    else if (selfway.size() > 0) {
        see_player_way_updated=false;
        if (currentway.empty()) {
            near = gamestate.currentLevel.nearPoint(self->position);
            currentway = gamestate.currentLevel.way(std::get<1>(near), selfway.at(selfwayidx));
            selfwayidx = (selfwayidx+1)%selfway.size();
        }
        
        self->target = gamestate.currentLevel.MapPoints[currentway.top()];
        
        // std::cout << currentway.top() << std::endl;

        if (distance(self->target, self->position) < self->hitCircleSize*2/5 && !currentway.empty()) {
            if (selfway.size() == 1) {
                self->chase_target = false;
                self->turn_target = false;
                return;
            }
            currentway.pop();
            if (currentway.empty()) {
                near = gamestate.currentLevel.nearPoint(self->position);
                currentway = gamestate.currentLevel.way(std::get<1>(near), selfway.at(selfwayidx));
                selfwayidx = (selfwayidx+1)%selfway.size();
                currentway.pop();
                if (currentway.empty()) {self->chase_target = false;self->turn_target = false;}
                else {self->target = gamestate.currentLevel.MapPoints[currentway.top()];}
            } else {
                self->chase_target = true;
                self->turn_target = true;
            }
        } else {
            self->chase_target = true;
            self->turn_target = true;
        }
    }
    else {
        see_player_way_updated=false;
        self->chase_target = false;
        self->turn_target = false;
    }
}

Enemy::Enemy(Point pos, Vector2 size, std::vector<int> way): inters(Nray), behaviour(way) {
    position = pos;
    float sl = sqrtf(size.x*size.x + size.y*size.y);
    hitCircleSize = sl*0.95;
    dirSizeAngle = acosf(size.x/sl);
    this->size = sl;
    hp = 3;
    type = ENEMY;
    stepsize = logf(gamestate.WinXf*gamestate.WinXf + gamestate.WinYf*gamestate.WinYf)/5;
    intersUpdated = false;
    move={0,0};
    updateBody();
}
void Enemy::updateBody() {
    p1 = {position.x + size * cosf(angleRad - dirSizeAngle), position.y + size * sinf(angleRad - dirSizeAngle)};
    p2 = {position.x + size * cosf(angleRad + dirSizeAngle), position.y + size * sinf(angleRad + dirSizeAngle)};
    p3 = {position.x + size * cosf(PI + angleRad + dirSizeAngle), position.y + size * sinf(PI + angleRad + dirSizeAngle)};
    p4 = {position.x + size * cosf(PI + angleRad - dirSizeAngle), position.y + size * sinf(PI + angleRad - dirSizeAngle)};
}

Enemy::~Enemy() {
    // decltype(inters)().swap(inters);
    // decltype(selfway)().swap(selfway);
};


void Enemy::makemove() {
    Object* collision;
    position.x += move.x * speed;
    if ((collision= collideCircle(this, position, hitCircleSize, move))) {
        if (collision->gentype == OBTACLE) move.x *= 1.1; 
        position.x -= move.x * speed;
    }
    
    position.y += move.y * speed;

    if ((collision= collideCircle(this, position, hitCircleSize, move))) {
        if (collision->gentype == OBTACLE) move.y *= 1.1;
        position.y -= move.y * speed;
    }
    move = {0,0};
}
void Enemy::update() {
    if (!alive) {
        selfColor = GRAY;
        collidable = false;
        opaque = true;
        return;
    }

    if (shocked) {
        if (shocktick > shockdurancy*TICK) {
            shocked = false;
        }
        dropItem();
        shocktick++;
        selfColor = {70,70,70, 200};
        viewColor = {50,50,50, 150};
        makemove();
        return;
    }
    
    const auto* player = gamestate.currentLevel.player;
    constexpr float frequentScanRange = 800;
    const bool playerNearby = player && distSquare(position, player->position) < frequentScanRange * frequentScanRange;
    // Keep distant enemies responsive to reflections without tying their work to frame rate.
    const int distantScanInterval = 12;
    if (player && (!intersUpdated || playerNearby || (tickcount + id) % distantScanInterval == 0)) {
        viewOrigin = position;
        float a = angle + hview;
        int countFound = 0;
        for (auto& ray : inters) {
            a -= delta;
            raycastLimitedReflections(ray, position, a, stepsize, this, viewLength);
            if (ray.ptr == player) ++countFound;
        }
        procent_found = behaviour.warned ? default_procent_found / 3 : default_procent_found;
        see_player = countFound > Nray * procent_found;
        intersUpdated = true;
    }
    if (!player) see_player = false;
    if (shocktick!=0) {
        see_player = true;
        shocktick = 0;
    }
    if (see_player || (!behaviour.currentway.empty() && behaviour.selfway.size()!=0) || shocktick!=0 || !firstUpdate
        || (behaviour.warned) || behaviour.lost) behaviour.update(this);

    if (!firstUpdate) firstUpdate = true;

    if (see_player) {
        selfColor = {200, 50, 50, 250};
        viewColor = {170,50,50,180};
    }
    else if (behaviour.warned) {
        selfColor = {150, 150, 50, 250};
        viewColor = {110,110,90,180};
    } else {
        selfColor = {130, 140, 90, 250};
        viewColor = {100,110,90,180};
    }

    // std::cout << "1" << std::endl;
    
    if (turn_target) {
        Vector2 targetdirection = {target.x - position.x, target.y - position.y};
        float targetangleRad = atan2f(targetdirection.y, targetdirection.x);
        
        
        float anglediffRad = targetangleRad - angleRad;
        
        // anglediffRad = constraintBetween(anglediffRad, -PI, PI);
        
        while (absf(anglediffRad) > PI) {
            int anglesign = signf(anglediffRad);
            anglediffRad = 2*PI - absf(anglediffRad);
            anglediffRad *= -anglesign;
        }

        angleRad += anglediffRad/8;
        // angleRad = targetangleRad;

        direction = {cosf(angleRad), sinf(angleRad)};
        angleRad = constraintBetween(angleRad, -2*PI, 2*PI);

        if (chase_target) {
            move.x += direction.x * (cosf(anglediffRad) + 0.1f);
            move.y += direction.y * (cosf(anglediffRad) + 0.1f);
        }
        // std::cout << angleRad << std::endl;
    }
    
    float dl = sqrtf(direction.x*direction.x + direction.y*direction.y);
    if (dl>0) {
        direction.x /= dl; direction.y /= dl;
        move.x /= dl/4;
        move.y /= dl/4;
    }

    // angleRad = atan2f(direction.y, direction.x);
    angle = angleRad*180/PI;
    
    
    makemove();

    updateBody();

    if (selfitem!=-1) {
        Item* itm = (Item*) gamestate.currentLevel.objects[selfitem];
        if (!itm->usable()) {
            dropItem();
            selfitem=-1;
        } else if (use_item) {
            itm->use(this);
            use_item = false;
        }
    } else {
        if (use_item) {
            if (!punching && punchtick > punchcooldown*TICK) {
                punching=true;
                punched=false;
                punchtick=0;
            }
        }
        use_item = false;
    }

    if (punching) {
        if (!punched) {
            Punch* p = NEW(Punch) Punch(position+direction*hitCircleSize, 
                punchsizeProcent*hitCircleSize,
                punchdurance*TICK,
                this);
            gamestate.currentLevel.projects.push_front(p);
            punched = true;
        }
        punchtick++;
        if (punchtick > TICK*punchdurance) {
            punching = false;
            punchtick=0;
        }
    }
    if (!punching && punchtick <= punchcooldown*TICK) punchtick++;
}
bool Enemy::intersects(const Point& p)  {
    return CheckCollisionPointTriangle(p, p1, p2, p3) || CheckCollisionPointTriangle(p, p3, p2, p4);
}
void Enemy::collidecallback(Entity* obj, const Point& point, const Vector2& direction)  {
    Vector2 dir = direction;
    if (obj->gentype == PROJECTILE) dir = dir * 0.1;
    move.x += dir.x/6;
    move.y += dir.y/6;
}

void Enemy::projectilecallback(Projectile* proj) {
    alive = false;
    dropItem();
}
