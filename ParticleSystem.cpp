#include "ParticleSystem.h"
#include <QRandomGenerator>
#include <cmath>

namespace {
int    rnd(int lo, int hi)
{
    return lo + QRandomGenerator::global()->bounded(hi - lo + 1);
}
double rndd(double lo, double hi)
{
    return lo + QRandomGenerator::global()->generateDouble() * (hi - lo);
}
}

// --- DebrisParticle ---
DebrisParticle::DebrisParticle(QPointF pos, QPointF vel, QColor color, float size, float life)
    : pos_(pos), vel_(vel), color_(color), size_(size), maxLife_(life)
{
    life_ = life;
}

void DebrisParticle::update()
{
    vel_.setY(vel_.y() + GRAVITY);
    vel_ *= DRAG;
    pos_ += vel_;
    life_ -= 1.0f;
}

void DebrisParticle::draw(QPainter* p) const
{
    const float t = life_ / maxLife_;
    QColor c = color_;
    c.setAlpha(static_cast<int>(qBound(0.0f, t * 255.0f, 255.0f)));
    p->fillRect(QRectF(pos_.x() - size_ * 0.5f, pos_.y() - size_ * 0.5f,
                       size_, size_), c);
}

// --- CircleParticle ---
CircleParticle::CircleParticle(QPointF pos, QPointF vel, QColor color,
                               float radius, float life,
                               float gravity, float drag)
    : pos_(pos), vel_(vel), color_(color), radius_(radius), maxLife_(life),
    gravity_(gravity), drag_(drag)
{
    life_ = life;
}

void CircleParticle::update()
{
    vel_.setY(vel_.y() + gravity_);
    vel_ *= drag_;
    pos_ += vel_;
    life_ -= 1.0f;
}

void CircleParticle::draw(QPainter* p) const
{
    const float t = life_ / maxLife_;
    QColor c = color_;
    c.setAlpha(static_cast<int>(qBound(0.0f, t * 255.0f, 255.0f)));
    p->setPen(Qt::NoPen);
    p->setBrush(c);
    const float r = radius_ * (0.3f + 0.7f * t);   // сжимается к концу жизни
    p->drawEllipse(pos_, r, r);
}

// --- SparkParticle ---
SparkParticle::SparkParticle(QPointF pos, QPointF vel, QColor color, float size, float life)
    : pos_(pos), vel_(vel), color_(color), size_(size), maxLife_(life)
{
    life_ = life;
}

void SparkParticle::update()
{
    vel_ *= DRAG;
    pos_ += vel_;
    life_ -= 1.0f;
}

void SparkParticle::draw(QPainter* p) const
{
    const float t = life_ / maxLife_;
    QColor c = color_;
    c.setAlpha(static_cast<int>(qBound(0.0f, t * 255.0f, 255.0f)));
    p->fillRect(QRectF(pos_.x() - size_ * 0.5f, pos_.y() - size_ * 0.5f,
                       size_, size_), c);
}

// --- RingParticle ---
RingParticle::RingParticle(QPointF pos, QColor color, float startR, float endR, float life)
    : pos_(pos), color_(color), radius_(startR), startR_(startR), endR_(endR), maxLife_(life)
{
    life_ = life;
}

void RingParticle::update()
{
    life_ -= 1.0f;
    const float t = 1.0f - (life_ / maxLife_);
    radius_ = startR_ + (endR_ - startR_) * t;
}

void RingParticle::draw(QPainter* p) const
{
    const float t = life_ / maxLife_;
    QColor c = color_;
    c.setAlpha(static_cast<int>(qBound(0.0f, t * 255.0f, 255.0f)));
    QPen pen(c);
    pen.setWidthF(2.0f);
    p->setPen(pen);
    p->setBrush(Qt::NoBrush);
    p->drawEllipse(pos_, radius_, radius_);
}

// --- ParticleSystem ---
ParticleSystem::ParticleSystem(int maxParticles)
    : maxParticles_(maxParticles)
{}

ParticleSystem::~ParticleSystem()
{
    clear();
}

void ParticleSystem::add(Particle* p)
{
    if (!p) return;
    particles_.append(p);
    while (particles_.size() > maxParticles_)
    {
        delete particles_.takeFirst();   // выкидываем самые старые
    }
}

void ParticleSystem::update()
{
    for (int i = particles_.size() - 1; i >= 0; --i)
    {
        Particle* p = particles_[i];
        if (!p)
        {
            particles_.removeAt(i); continue;
        }
        p->update();
        if (!p->isAlive())
        {
            delete p;
            particles_.removeAt(i);
        }
    }
}

void ParticleSystem::draw(QPainter* p) const
{
    for (const Particle* pt : particles_)
        if (pt) pt->draw(p);
}

void ParticleSystem::clear()
{
    qDeleteAll(particles_);
    particles_.clear();
}

// --- Рецепты ---
void ParticleSystem::spawnDebrisBurst(QPointF center, QColor color,
                                      int count, float energyBoost)
{
    for (int i = 0; i < count; ++i)
    {
        QPointF pos = center;
        pos.rx() += rnd(-3, 3);
        pos.ry() += rnd(-3, 3);
        const double angle = rnd(0, 359) * M_PI / 180.0;
        const double speed = rndd(1.5, 3.5) * energyBoost;
        QPointF vel(std::cos(angle) * speed, std::sin(angle) * speed);
        add(new DebrisParticle(pos, vel, color, rnd(2, 5), rnd(18, 30)));
    }
}

void ParticleSystem::spawnJuiceBurst(QPointF center, QColor color,
                                     int count, float radius, float speed)
{
    for (int i = 0; i < count; ++i)
    {
        QPointF pos = center;
        pos.rx() += rnd(-2, 2);
        pos.ry() += rnd(-2, 2);
        const double angle = rnd(0, 359) * M_PI / 180.0;
        const double spd = rndd(speed * 0.5, speed);
        QPointF vel(std::cos(angle) * spd, std::sin(angle) * spd);
        add(new CircleParticle(pos, vel, color, radius, rnd(20, 35), 0.3f, 0.96f));
    }
}

void ParticleSystem::spawnSparkBurst(QPointF center, QColor color,
                                     int count, float speed)
{
    for (int i = 0; i < count; ++i)
    {
        const double angle = rnd(0, 359) * M_PI / 180.0;
        const double spd = rndd(speed * 0.3, speed);
        QPointF vel(std::cos(angle) * spd, std::sin(angle) * spd);
        add(new SparkParticle(center, vel, color, rnd(2, 4), rnd(12, 20)));
    }
}

void ParticleSystem::spawnPopRing(QPointF center, QColor color,
                                  float startR, float endR, float life)
{
    add(new RingParticle(center, color, startR, endR, life));
}
