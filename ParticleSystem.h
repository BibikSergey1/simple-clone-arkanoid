#pragma once

#include <QPainter>
#include <QPointF>
#include <QVector>
#include <QColor>

// === Базовый класс ===
// Наследники реализуют конкретную физику (гравитация, затухание, форма).
class Particle
{
public:
    virtual ~Particle() = default;
    virtual void update() = 0;
    virtual void draw(QPainter* p) const = 0;
    virtual bool isAlive() const { return life_ > 0.0f; }

protected:
    float life_ = 1.0f;   // тики до смерти
};

// === Готовые типы частиц ===

// Квадратный осколок с гравитацией (кирпичи, «пиксельные» биты)
class DebrisParticle : public Particle
{
public:
    DebrisParticle(QPointF pos, QPointF vel, QColor color, float size, float life);
    void update() override;
    void draw(QPainter* p) const override;
private:
    QPointF pos_, vel_;
    QColor  color_;
    float   size_, maxLife_;
    static constexpr float GRAVITY = 0.35f;
    static constexpr float DRAG    = 0.97f;
};

// Круглая капля/искра (Например, яблоко в змейке, «сочные» взрывы)
class CircleParticle : public Particle
{
public:
    CircleParticle(QPointF pos, QPointF vel, QColor color, float radius, float life,
                   float gravity = 0.0f, float drag = 1.0f);
    void update() override;
    void draw(QPainter* p) const override;
private:
    QPointF pos_, vel_;
    QColor  color_;
    float   radius_, maxLife_, gravity_, drag_;
};

// Быстрая вспышка-искорка (счёт, «молния»)
class SparkParticle : public Particle
{
public:
    SparkParticle(QPointF pos, QPointF vel, QColor color, float size, float life);
    void update() override;
    void draw(QPainter* p) const override;
private:
    QPointF pos_, vel_;
    QColor  color_;
    float   size_, maxLife_;
    static constexpr float DRAG = 0.92f;
};

// Расширяющееся кольцо (pop-эффект «что-то произошло здесь»)
class RingParticle : public Particle
{
public:
    RingParticle(QPointF pos, QColor color, float startR, float endR, float life);
    void update() override;
    void draw(QPainter* p) const override;
private:
    QPointF pos_;
    QColor  color_;
    float   radius_, startR_, endR_, maxLife_;
};

// === Контейнер ===
class ParticleSystem
{
public:
    explicit ParticleSystem(int maxParticles = 500);
    ~ParticleSystem();

    void add(Particle* p);            // берёт владение
    void update();
    void draw(QPainter* p) const;
    void clear();
    int  count() const { return particles_.size(); }

    // --- Готовые «рецепты» ---
    void spawnDebrisBurst(QPointF center, QColor color, int count,
                          float energyBoost = 1.0f);
    void spawnJuiceBurst(QPointF center, QColor color, int count,
                         float radius = 4.0f, float speed = 4.0f);
    void spawnSparkBurst(QPointF center, QColor color, int count,
                         float speed = 5.0f);
    void spawnPopRing(QPointF center, QColor color,
                      float startR = 4.0f, float endR = 32.0f, float life = 14.0f);

private:
    QVector<Particle*> particles_;
    int maxParticles_;
};
