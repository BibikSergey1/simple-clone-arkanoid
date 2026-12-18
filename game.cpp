#include "game.h"
#include <QDebug>
#include <QPainter>
#include <QBitmap>
#include <QTime>
#include <QTimer>
#include <QRandomGenerator>
#include <widget.h>
#include <cmath>
#include <QPointer>
#include <QFile>
#include "EnemySprite.h"

std::unique_ptr<Game> Game::m_instance = nullptr;

Game::Game(QObject* parent)
    : QObject(parent)
    , m_left(false)
    , m_right(false)
{
}

void Game::resetPaddleWidth()
{
    if (!m_paddleBonusActive)
        return;

    int oldCenter = m_sprite_paddle->getPosition().x() + m_sprite_paddle->getWidth() / 2;
    int newLeft = oldCenter - m_originalPaddleWidth / 2;

    int leftBound = m_paddle_bounds.left();
    int rightBound = m_paddle_bounds.right();
    if (newLeft < leftBound)
        newLeft = leftBound;
    else if (newLeft + m_originalPaddleWidth > rightBound)
        newLeft = rightBound - m_originalPaddleWidth;

    m_sprite_paddle->kill();

    m_sprite_paddle = new Sprite(m_pixmap_paddle, m_paddle_bounds, BA_STOP, this);
    m_sprite_paddle->setPosition(newLeft, PADDLE_Y);
    m_game_engine->addSprite(m_sprite_paddle);

    m_paddleBonusActive = false;
    m_paddleBonusTimer->stop();
}

void Game::disableFastBall()
{
    if (!m_fastBallActive)
        return;
    m_fastBallActive = false;
    m_currentMaxBallSpeed = MAX_BALL_SPEED;

    for (int i = 0; i < BALLS; ++i)
    {
        if (m_sprite_ball[i])
        {
            QPoint vel = m_sprite_ball[i]->getVelocity();
            double vx = static_cast<double>(vel.x()) / m_fastBallSpeedFactor;
            double vy = static_cast<double>(vel.y()) / m_fastBallSpeedFactor;
            int newVx = qRound(vx);
            int newVy = qRound(vy);

            if (newVx == 0 && newVy == 0)
            {
                newVx = (vel.x() > 0) ? 2 : (vel.x() < 0) ? -2 : 2;
                newVy = (vel.y() > 0) ? 2 : (vel.y() < 0) ? -2 : 2;
            }

            m_sprite_ball[i]->setVelocity(newVx, newVy);
            m_sprite_ball[i]->setPixmap(m_pixmap_ball);
            QRect pos = m_sprite_ball[i]->getPosition();
            m_sprite_ball[i]->setPosition(pos);
        }
    }
}

Game* Game::getInstance()
{
    if(!m_instance)
    {
        m_instance.reset(new Game());
        qDebug() << "Game instance created";
    }

    return m_instance.get();
}

bool Game::gameInitialize(int w, int h)
{
    if (m_game_engine)
    {
        qDebug() << "Reinitializing game";
    }

    m_game_engine.reset(new GameEngine(w, h));

    m_width_wnd = w;
    m_height_wnd = h;

    m_enemyExists = false;

    qDebug() << "Game initialized";
    return true;
}

void Game::gameEnd()
{
    m_game_engine->cleanupSprites();
    m_particles.clear();
}

void Game::gameStart()
{
    initRandomGenerator();

    if (!loadTextures())
    {
        qCritical() << "Failed to load textures";
        return;
    }

    setupMask();

    m_bonusPixmaps[BONUS_RED_STAR] = &m_pixmap_bonus_red_star;
    m_bonusPixmaps[BONUS_GREEN_STAR] = &m_pixmap_bonus_green_star;
    m_bonusPixmaps[BONUS_BLUE_STAR] = &m_pixmap_bonus_blue_star;
    m_bonusPixmaps[BONUS_LIFE] = &m_pixmap_bonus_life;

    for (int i = 0; i < BALLS; ++i)
        m_sprite_ball[i] = nullptr;

    m_paddleBonusActive = false;
    m_paddleBonusTimer = new QTimer(this);
    m_paddleBonusTimer->setSingleShot(true);
    connect(m_paddleBonusTimer, &QTimer::timeout, this, &Game::resetPaddleWidth);

    m_fastBallActive = false;
    m_fastBallSpeedFactor = 1.5f;
    m_fastBallTimer = new QTimer(this);
    m_fastBallTimer->setSingleShot(true);
    connect(m_fastBallTimer, &QTimer::timeout, this, &Game::disableFastBall);

    m_currentMaxBallSpeed = MAX_BALL_SPEED;

    m_blockHitSound = new QSoundEffect(this);
    m_blockHitSound->setSource(QUrl("qrc:/sounds/click4.wav"));
    m_blockHitSound->setVolume(0.5f); // громкость 50%

    m_solidBlockHitSound = new QSoundEffect(this);
    m_solidBlockHitSound->setSource(QUrl("qrc:/sounds/click.wav"));
    m_solidBlockHitSound->setVolume(0.5f);

    m_paddleHitSound = new QSoundEffect(this);
    m_paddleHitSound->setSource(QUrl("qrc:/sounds/connect.wav"));
    m_paddleHitSound->setVolume(0.6f);

    m_saucerHitSound = new QSoundEffect(this);
    m_saucerHitSound->setSource(QUrl("qrc:/sounds/click3.wav"));
    m_saucerHitSound->setVolume(0.5f);

    m_explodeSound = new QSoundEffect(this);
    m_explodeSound->setSource(QUrl("qrc:/sounds/explode.wav"));
    m_explodeSound->setVolume(0.5f);

    qsrand(QTime(0,0,0).secsTo(QTime::currentTime()));
    newGame();

    qDebug() << "Game started with all resources loaded";
}

void Game::createLevel()
{
    m_count_blocks = 0;
    QString level;
    if (m_level == 1)
    {
        level =
            "BBBBBBBBBBB"
            "BBBBUUBBBBB"
            " BBBBUBBBB "
            "  BBBUBBB  "
            "   BBUBB   "
            "    UUU    ";
    }
    else if (m_level == 2)
    {
        level =
            "    UUU    "
            "   RUBUR   "
            "  RBBBUBR  "
            " RBBBUBBBR "
            " RBBUBBBBR "
            "RRRRUUURRRR";
    }
    else if (m_level == 3)
    {
        level =
            "BBBBUUBBBBB"
            "BBBBBBUBBBB"
            "SBBBUUBBBBS"
            "SBBBBBUBBBS"
            "SBBBUUBBBBS"
            "SSSSSSSSSSS";
    }
    else if (m_level == 4)
    {
        level =
            "                "
            "                "
            " BBBBSU  USBBBB "
            " BBBBSU  USBBBB "
            " BSSSSU  USSSSB "
            " BSBBBU  UBBBSB "
            " BSBBBUUUUBBBSB "
            " BSSSS   USSSSB "
            " BBBBS   USBBBB "
            " BBBBS   USBBBB "
            " BSSSS   USSSSB "
            "                "
            "                ";
    }
    else if (m_level == 5)
    {
        level =
            "               "
            "               "
            "BBBBBUUUUUUBBBB"
            "SSSBBUUBBBBBSSS"
            "BBBBBUUUUUUBBBB"
            "BUUBBBBBBUUBUUB"
            "BUUBBBSSSUUBUUB"
            "BBBBBUUUUUUBBBB"
            "               "
            "               "
            "               "
            "               "
            "               ";
    }
    else if (m_level == 6)
    {
        level =
            "              "
            "              "
            "SSSSSSSSSSSSUU"
            "UUUSUUUUUSBBBB"
            "UUUSUUUUUSBUUB"
            "UUUSUUUUUSBUUU"
            "UUUSUUSUUSBUUU"
            "SUUSUUSUUSBBBB"
            "SUUSUUSUUSBUUB"
            "SUUUUUSUUUBUUB"
            "SUUUUUSUUUBBBB"
            "SSSSSSSSSSSSSS";
    }
    else if(m_level == 7)
    {
        m_game_win = true;
        return;
    }

    int m_num_block_rows = NUM_BLOCK_ROWS;
    int m_num_block_cols = NUM_BLOCK_COLS;
    if (m_level == 4)
    {
        m_num_block_rows += 7;
        m_num_block_cols += 5;
    }
    else if (m_level == 5)
    {
        m_num_block_rows += 7;
        m_num_block_cols += 4;
    }
    else if (m_level == 6)
    {
        m_num_block_rows += 6;
        m_num_block_cols += 3;
    }
    int m_block_x_gap = BLOCK_X_GAP;
    int m_block_y_gap = BLOCK_Y_GAP;

    int m_block_origin_x = BLOCK_ORIGIN_X;
    if (m_level == 4)
    {
        m_block_origin_x -= 100;
    }
    else if (m_level == 5)
    {
        m_block_origin_x -= 80;
    }
    else if (m_level == 6)
    {
        m_block_origin_x -= 16;
    }
    int m_block_origin_y = BLOCK_ORIGIN_Y;
    if (m_level == 4)
    {
        m_block_origin_y -= 50;
    }
    else if (m_level == 5)
    {
        m_block_origin_y -= 50;
    }
    else if (m_level == 6)
    {
        m_block_origin_y -= 56;
    }
    int y1 = m_block_origin_y;

    for (int row = 0; row < m_num_block_rows; ++row)
    {
        int x1 = m_block_origin_x;

        for (int col = 0; col < m_num_block_cols; ++col)
        {
            QChar ch = level.at(col + row * m_num_block_cols);
            if(ch == ' ')
            {
                x1 += m_block_x_gap;
                continue;
            }

            Sprite* pBlock = nullptr;
            if(ch == 'B')
            {
                pBlock = new Sprite(m_pixmap_block, m_bounds, BA_BOUNCE);
                ++m_count_blocks;
            }
            else if(ch == 'U')
            {
                pBlock = new Sprite(m_pixmap_block_blue, m_bounds, BA_BOUNCE);
                ++m_count_blocks;
            }
            else if(ch == 'R')
            {
                pBlock = new Sprite(m_pixmap_block_2hit, m_bounds, BA_BOUNCE);
                ++m_count_blocks;
            }
            else if(ch == 'S')
            {
                pBlock = new Sprite(m_pixmap_block_solid, m_bounds, BA_BOUNCE);
            }

            if (pBlock)
            {
                pBlock->setPosition(x1, y1);
                m_game_engine->addSprite(pBlock);
            }
            x1 += m_block_x_gap;
        }
        y1 += m_block_y_gap;
    }

    addEnemy();
}

void Game::createBall()
{
    Sprite* newBall = new Sprite(m_pixmap_ball, m_game_bounds, BA_BOUNCE, this);
    newBall->setPosition(m_width_wnd/2 - newBall->getWidth()/2,
                         m_sprite_paddle->getPosition().y() - newBall->getHeight());

    newBall->enableTrail(4, 160);

    m_game_engine->addSprite(newBall);
    m_sprite_ball[0] = newBall;
    for (int i = 1; i < BALLS; ++i)
        m_sprite_ball[i] = nullptr;
}

void Game::newGame()
{
    m_game_engine->cleanupSprites();

    m_bounds = QRect(0, 0, m_width_wnd, m_height_wnd);

    m_game_bounds = QRect(BALL_MARGIN_LEFT,
                          BLOCK_SIZE.height() * 2 - UP_MARGIN,
                          m_width_wnd-BALL_MARGIN_RIGHT,
                          m_height_wnd - 1);

    m_paddle_bounds = QRect(PADDLE_MARGIN_LEFT,
                            BLOCK_SIZE.height() * 2 - UP_MARGIN,
                            m_width_wnd-PADDLE_MARGIN_RIGHT,
                            m_height_wnd);

    m_sprite_paddle = new Sprite(m_pixmap_paddle, m_paddle_bounds, BA_STOP, this);
    m_sprite_paddle->setPosition(m_width_wnd/2-m_sprite_paddle->getWidth()/2, PADDLE_Y);
    m_game_engine->addSprite(m_sprite_paddle);
    m_originalPaddleWidth = m_sprite_paddle->getWidth();
    m_originalPaddleHeight = m_sprite_paddle->getHeight();

    m_level = 1;
    createLevel();

    createBall();

    QTimer::singleShot(DELAY_MS, this, [this]()
    {
        if (!m_game_engine)
            return;

        m_vel_x = BALL_SPEED;
        m_vel_y = BALL_SPEED;

        for (auto& sprite : *m_game_engine)
        {
            if (sprite->getPixmap().cacheKey() == m_pixmap_ball.cacheKey())
            {
                sprite->setVelocity(random(-m_vel_x, m_vel_x), -m_vel_y);
            }
        }

        m_ballLaunched = true;
    });

    m_background = std::make_unique<StarryBackground>(m_width_wnd, m_height_wnd);

    m_sprite_saucer = new Sprite(m_pixmap_saucer, m_game_bounds, BA_BOUNCE);
    m_sprite_saucer->setPosition(m_width_wnd / 2, BLOCK_SIZE.height() * 2);
    m_sprite_saucer->setVelocity(3, 1);
    m_game_engine->addSprite(m_sprite_saucer);

    m_pause = false;
    m_num_lives = 3;
    m_game_over = false;
    m_game_win = false;
    next_level = false;
    m_ballLaunched = false;

    if (m_paddleBonusActive)
        resetPaddleWidth();

    m_paddleBonusActive = false;

    m_enemyRespawnTimer = new QTimer(this);
    m_enemyRespawnTimer->setSingleShot(true);
    connect(m_enemyRespawnTimer, &QTimer::timeout, this, &Game::respawnEnemy);

    m_paddleShieldFrames = 0;

    resetBallAcceleration();

    m_particles.clear();
}

void Game::gameActivate()
{
    m_pause = false;
}

void Game::gameDeactivate()
{
    m_pause = true;
}

void Game::removeEnemy()
{
    if (m_enemyRespawnTimer && m_enemyRespawnTimer->isActive())
        m_enemyRespawnTimer->stop();

    if (m_enemyExists)
    {
        m_game_engine->cleanupSprites(m_pixmap_bat);
        m_enemyExists = false;
    }

    m_game_engine->cleanupSprites(m_pixmap_missile_bat);
}

void Game::respawnEnemy()
{
    if (!m_enemyExists)
    {
        addEnemy();
    }
}

void Game::scheduleEnemyRespawn(int delayMs)
{
    if (m_enemyRespawnTimer->isActive())
        m_enemyRespawnTimer->stop();
    m_enemyRespawnTimer->start(delayMs);
}

void Game::drawWalls(QPainter* p)
{
    const int topOffset = 25;

    int blockH = m_pixmap_wall_h.height();
    int blockW_h = m_pixmap_wall_h.width();
    int blockV = m_pixmap_wall_v.width();
    int blockH_v = m_pixmap_wall_v.height();

    int gap = 2;

    int topY = topOffset;
    for (int x = 1; x + blockW_h <= m_width_wnd; x += blockW_h + gap)
    {
        p->drawPixmap(x, topY, blockW_h, blockH, m_pixmap_wall_h);
    }

    int leftX = 0;
    int startY = topY + blockH + gap;
    for (int y = startY; y + blockH_v <= m_height_wnd; y += blockH_v + gap)
    {
        p->drawPixmap(leftX, y, blockV, blockH_v, m_pixmap_wall_v);
    }

    int rightX = m_width_wnd - blockV;
    for (int y = startY; y + blockH_v <= m_height_wnd; y += blockH_v + gap)
    {
        p->drawPixmap(rightX, y, blockV, blockH_v, m_pixmap_wall_v);
    }
}

void Game::gamePaint(QPainter* p)
{
    m_background->draw(p);

    if (!m_game_over)
    {
        if (!m_game_win)
        {
            m_game_engine->drawSprites(p);
            drawParticles(p);

            int startX = 10;
            int spacing = m_pixmap_paddle_sm.width() + 5;
            for (int ii = 0; ii < m_num_lives; ++ii)
            {
                p->drawPixmap(startX + ii * spacing, 8, m_pixmap_paddle_sm);
            }

            drawWalls(p);

            if (m_pause)
                p->drawPixmap(m_width_wnd/2-m_pixmap_pause.width()/2, m_height_wnd/2, m_pixmap_pause);
        }
        else
        {
            p->drawPixmap(m_width_wnd/2-m_pixmap_win.width()/2, m_height_wnd/3, m_pixmap_win);
        }
    }
    else
    {
        p->drawPixmap(m_width_wnd/2-m_pixmap_game_over.width()/2, m_height_wnd/3, m_pixmap_game_over);
    }

    // Для отладки.
    p->setPen(Qt::yellow);
    p->drawText(m_width_wnd - 160, 16,
                QString("Accel: %1").arg(m_speedAccel, 0, 'f', 2));
}

void Game::gameCycle()
{
    m_background->update();

    // Затухание screen shake — на КАЖДЫЙ тик ровно один шаг.
    // Размещено в начале цикла, чтобы свежезапущенный shake
    // не «съедался» в том же кадре.
    if (m_shakeFrames > 0)
    {
        --m_shakeFrames;
        m_shakeIntensity *= 0.7f;
        if (m_shakeFrames == 0 || m_shakeIntensity < 0.5f)
        {
            m_shakeFrames    = 0;
            m_shakeIntensity = 0.0f;
        }
    }

    if (!m_game_over)
    {
        if (!m_game_win)
        {
            if(!m_pause)
            {
                processKeys();
                m_game_engine->updateSprites();
                updateParticles();

                updateSaucer();

                for (int i = 0; i < BALLS; ++i)
                {
                    Sprite* ball = m_sprite_ball[i];
                    if (ball)
                    {
                        if (ball->getPosition().bottom() > m_height_wnd)
                        {
                            ball->kill();
                        }
                    }
                }
            }
        }
    }

    if (m_paddleShieldFrames > 0)
        m_paddleShieldFrames--;
}

bool Game::spriteCollision(Sprite* pSpriteHitter, Sprite* pSpriteHittee)
{
    const QPixmap& pHitter = pSpriteHitter->getPixmap();
    const QPixmap& pHittee = pSpriteHittee->getPixmap();

    if((pHitter == m_pixmap_ball || pHitter == m_pixmap_ball_fast)
        && (pHittee == m_pixmap_block
            || pHittee == m_pixmap_block_blue
            || pHittee == m_pixmap_block_2hit
            || pHittee == m_pixmap_block_damaged
            || pHittee == m_pixmap_block_solid))
    {
        collisBallBricks(pSpriteHitter, pSpriteHittee);
        return true;
    }

    if((pHitter == m_pixmap_ball || pHitter == m_pixmap_ball_fast)
        && pSpriteHittee == m_sprite_paddle)
    {
        collisBallPaddle(pSpriteHitter, pSpriteHittee);
        return true;
    }

    if((pHitter == m_pixmap_bonus_red_star
         || pHitter == m_pixmap_bonus_green_star
         || pHitter == m_pixmap_bonus_blue_star
         || pHitter == m_pixmap_bonus_life) && pSpriteHittee == m_sprite_paddle)
    {
        collisBonusPaddle(pSpriteHitter, pSpriteHittee);
        return true;
    }

    // Столкновение мяча с летающей тарелкой
    if (((pHitter == m_pixmap_ball || pHitter == m_pixmap_ball_fast)
         && pHittee == m_pixmap_saucer))
    {
        collisBallSaucer(pSpriteHitter, pSpriteHittee);
        return true;
    }

    // Столкновение мяча (обычного или быстрого) с врагом
    if ((pHitter == m_pixmap_ball || pHitter == m_pixmap_ball_fast) && pHittee == m_pixmap_bat)
    {
        collisBallEnemy(pSpriteHitter, pSpriteHittee);
        return true;
    }

    // Столкновение мяча с бомбой
    if ((pHitter == m_pixmap_ball || pHitter == m_pixmap_ball_fast) && pHittee == m_pixmap_missile_bat)
    {
        collisBallMissile(pSpriteHitter, pSpriteHittee);
        return true;
    }

    // Столкновение бомбы с ракеткой (оба порядка)
    if ((pHitter == m_pixmap_missile_bat && pSpriteHittee == m_sprite_paddle) ||
        (pSpriteHitter == m_sprite_paddle && pHittee == m_pixmap_missile_bat))
    {
        collisMissilePaddle(pSpriteHitter, pSpriteHittee);
        return true;
    }

    return false;
}

void Game::collisBallEnemy(Sprite* pBall, Sprite* pEnemy)
{
    createExplosion(pBall, pEnemy);

    pEnemy->kill();
    m_enemyExists = false;

    scheduleEnemyRespawn(5000); // респавн через 5 секунд

    // Отскок мяча
    QPoint vel = pBall->getVelocity();
    vel.setY(-vel.y());
    pBall->setVelocity(vel);

    m_solidOnlyHits = 0;
}

void Game::createExplosion(Sprite* pHitter, Sprite* pHittee)
{
    QRect rcPos;
    if (pHittee == m_sprite_enemy)
        rcPos = pHittee->getPosition();
    else
        rcPos = pHitter->getPosition();

    Sprite* pSprite = new Sprite(m_pixmap_explosion, m_game_bounds);
    pSprite->setNumFrames(8, true);
    pSprite->setFrameDelay(4);
    pSprite->setPosition(rcPos.left(), rcPos.top());
    m_game_engine->addSprite(pSprite);

    if (m_explodeSound && m_explodeSound->isLoaded())
    {
        m_explodeSound->play();
    }
}

void Game::collisBallMissile(Sprite* pBall, Sprite* pMissile)
{
    createExplosion(pBall, pMissile);

    // Убиваем бомбу
    pMissile->kill();
    // Мяч не меняет скорость (пролетает сквозь)
}

void Game::collisMissilePaddle(Sprite* pBall, Sprite* pMissile)
{
    // Убиваем бомбу
    pMissile->kill();
    createExplosion(pBall, pMissile);

    // Если мяч уже отскочил в этом кадре – не отнимаем жизнь
    if (m_paddleShieldFrames > 0)
    {
        return;
    }

    // Иначе – потеря жизни
    loseLife();
}

void Game::collisBallPaddle(Sprite* pSpriteHitter, Sprite* pSpriteHittee)
{
    // 1. Отскок только когда мяч движется ВНИЗ (y > 0)
    //    Если мяч летит вверх или горизонтально, столкновение не обрабатываем,
    //    чтобы избежать многократных отскоков при застревании.
    if (pSpriteHitter->getVelocity().y() <= 0)
        return;

    // 2. Точка на нижней грани мяча (центр)
    //    Берём середину нижней стороны мяча – именно она первой касается ракетки.
    QPoint ballBottom(pSpriteHitter->getPosition().x() + pSpriteHitter->getWidth() / 2,
                      pSpriteHitter->getPosition().y() + pSpriteHitter->getHeight());

    // 3. Прямоугольник ракетки
    QRect paddleRect(pSpriteHittee->getPosition().x(),
                     pSpriteHittee->getPosition().y(),
                     pSpriteHittee->getWidth(),
                     pSpriteHittee->getHeight());

    // 4. Если точка не внутри ракетки — выходим
    if (!paddleRect.contains(ballBottom))
        return;

    m_solidOnlyHits = 0;// Сброс счётчика "скучных" столкновений

    // Воспроизводим звук
    if (m_paddleHitSound && !m_paddleHitSound->isPlaying())
        m_paddleHitSound->play();

    // 5. Смещение от центра ракетки (-1..1)
    //    Вычисляем, как далеко от центра ракетки пришёлся удар.
    //    Значение -1 означает крайний левый край, +1 – крайний правый.
    double paddleCenterX = pSpriteHittee->getPosition().x() + pSpriteHittee->getWidth() / 2.0;
    double offset = (ballBottom.x() - paddleCenterX) / (pSpriteHittee->getWidth() / 2.0);
    offset = qBound(-1.0, offset, 1.0);

    // 6. Максимальный угол отскока (60 градусов)
    //    Угол изменяется от -60° (влево) до +60° (вправо) пропорционально смещению.
    //    При ударе в центр угол = 0 → мяч летит строго вверх.
    const double MAX_ANGLE = M_PI / 3.0;
    double angle = offset * MAX_ANGLE;

    // 7. Текущая скорость (модуль)
    //    Вычисляем длину вектора скорости мяча до удара.
    QPoint oldVel = pSpriteHitter->getVelocity();

    double speed = std::hypot(oldVel.x(), oldVel.y());
    //    Ограничиваем скорость: минимум = BALL_SPEED * 1.25 (чуть выше стартовой),
    //    максимум = MAX_BALL_SPEED. Так мяч не будет слишком медленным или быстрым.
    speed = qBound(effectiveBaseBallSpeed(),
                   speed,
                   static_cast<double>(effectiveMaxBallSpeed()));

    // 8. Новые компоненты скорости
    //    Пересчитываем скорость из желаемого модуля и угла.
    //    newVelY отрицательная, потому что мяч должен лететь вверх (против оси Y).
    double newVelX = speed * std::sin(angle);
    double newVelY = -speed * std::cos(angle); // минус, чтобы лететь вверх

    // 9. Горизонтальная скорость не должна быть слишком маленькой
    //    Иначе мяч будет почти вертикально ходить, что скучно.
    if (std::abs(newVelX) < 1.5)
        newVelX = (newVelX >= 0) ? 1.5 : -1.5;

    // 10. Устанавливаем скорость
    //     Приводим к int, т.к. в Sprite скорость хранится как QPoint (целые).
    pSpriteHitter->setVelocity(static_cast<int>(newVelX),
                               static_cast<int>(newVelY));

    // 11. Выталкиваем мяч вверх, чтобы не застревал
    //     Без этого мяч может остаться внутри ракетки на следующий кадр
    //     и вызвать повторный отскок или залипание.
    pSpriteHitter->setPosition(pSpriteHitter->getPosition().x(),
                               pSpriteHitter->getPosition().y() - 2);

    m_paddleShieldFrames = SHIELD_DURATION;

    // Ускоряем мяч за каждый удар о платформу
    m_speedAccel = qMin(m_speedAccel + SPEED_ACCEL_PER_PADDLE, SPEED_ACCEL_MAX);
}

void Game::collisBonusPaddle(Sprite* pSpriteHitter, Sprite* pSpriteHittee)
{
    if (!pSpriteHitter || !pSpriteHittee)
    {
        return;
    }

    QRect rectHitter(pSpriteHitter->getPosition().x(),
                     pSpriteHitter->getPosition().y(),
                     pSpriteHitter->getWidth(),
                     pSpriteHitter->getHeight());

    QRect rectHittee(pSpriteHittee->getPosition().x(),
                     pSpriteHittee->getPosition().y(),
                     pSpriteHittee->getWidth(),
                     pSpriteHittee->getHeight());

    if (!rectHitter.intersects(rectHittee))
    {
        return;
    }

    pSpriteHitter->kill();


    if (pSpriteHitter->getPixmap() == m_pixmap_bonus_red_star)
    {
        QPoint existingBallPos;
        int currentBalls = 0;

        for (auto it = m_game_engine->begin(); it != m_game_engine->end(); ++it)
        {
            Sprite* sprite = *it;
            if (!sprite) continue;
            const QPixmap& pix = sprite->getPixmap();
            if (pix == m_pixmap_ball || pix == m_pixmap_ball_fast)
            {
                ++currentBalls;
                if (existingBallPos.isNull())
                    existingBallPos = sprite->getPosition().topLeft();
            }
        }

        int ballsToAdd = 3 - currentBalls;
        if (ballsToAdd > 0 && !existingBallPos.isNull())
        {
            for (int i = 0; i < BALLS && ballsToAdd > 0; ++i)
            {
                if (m_sprite_ball[i] == nullptr)
                {
                    // Создаём новый мяч (обычный или быстрый в зависимости от активного бонуса)
                    Sprite* newBall = new Sprite(m_pixmap_ball, m_game_bounds, BA_BOUNCE, this);
                    newBall->setPosition(existingBallPos);
                    newBall->enableTrail(4, 160);

                    float factor = m_fastBallActive ? m_fastBallSpeedFactor : 1.0f;
                    int baseVelX = random(-m_vel_x, m_vel_x);
                    int baseVelY = -m_vel_y;
                    newBall->setVelocity(static_cast<int>(baseVelX * factor),
                                         static_cast<int>(baseVelY * factor));

                    if (m_fastBallActive)
                        newBall->setPixmap(m_pixmap_ball_fast);
                    else
                        newBall->setPixmap(m_pixmap_ball);

                    m_game_engine->addSprite(newBall);
                    m_sprite_ball[i] = newBall;

                    --ballsToAdd;
                }
            }
        }
    }
    else if (pSpriteHitter->getPixmap() == m_pixmap_bonus_green_star)
    {
        if (!m_paddleBonusActive)
        {
            // Запоминаем текущий левый край
            int oldLeft = m_sprite_paddle->getPosition().x();

            // Удаляем старую ракетку
            m_sprite_paddle->kill();

            // Новая ширина
            int newWidth = static_cast<int>(m_originalPaddleWidth * 1.5);
            int delta = newWidth - m_originalPaddleWidth;

            // Вычисляем новый левый край для симметричного расширения
            int newLeft = oldLeft - delta / 2;

            // Проверка границ
            int leftBound = m_paddle_bounds.left();
            int rightBound = m_paddle_bounds.right();
            if (newLeft < leftBound)
                newLeft = leftBound;
            else if (newLeft + newWidth > rightBound)
                newLeft = rightBound - newWidth;

            // Создаём новую ракетку с увеличенным pixmap
            QPixmap newPix = m_pixmap_paddle.scaled(newWidth, m_originalPaddleHeight,
                                                    Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
            m_sprite_paddle = new Sprite(newPix, m_paddle_bounds, BA_STOP, this);
            m_sprite_paddle->setPosition(newLeft, PADDLE_Y);

            m_game_engine->addSprite(m_sprite_paddle);

            m_paddleBonusActive = true;
            m_paddleBonusTimer->start(10000);
        }
        else
        {
            // Продлеваем таймер
            m_paddleBonusTimer->start(10000);
        }
    }
    else if (pSpriteHitter->getPixmap() == m_pixmap_bonus_blue_star)
    {
        if (!m_fastBallActive)
        {
            m_fastBallActive = true;
            m_currentMaxBallSpeed = static_cast<int>(MAX_BALL_SPEED * m_fastBallSpeedFactor);

            for (int i = 0; i < BALLS; ++i)
            {
                if (m_sprite_ball[i])
                {
                    QPoint vel = m_sprite_ball[i]->getVelocity();
                    vel.setX(static_cast<int>(vel.x() * m_fastBallSpeedFactor));
                    vel.setY(static_cast<int>(vel.y() * m_fastBallSpeedFactor));
                    m_sprite_ball[i]->setVelocity(vel);
                }
            }
            setAllBallsPixmap(true);
            m_fastBallTimer->start(10000);
        }
        else
        {
            m_fastBallTimer->start(10000);
        }
    }
    else if (pSpriteHitter->getPixmap() == m_pixmap_bonus_life)
    {
        const int MAX_LIVES = 5;
        if (m_num_lives < MAX_LIVES)
        {
            ++m_num_lives;
        }
    }
}

void Game::collisBallSaucer(Sprite* pBall, Sprite* pSaucer)
{
    QRect ballRect = pBall->getPosition();
    QRect saucerRect = pSaucer->getPosition();
    QPoint ballVel = pBall->getVelocity();

    // 1. Рассчитаем перекрытие по осям
    int overlapLeft   = ballRect.right() - saucerRect.left();
    int overlapRight  = saucerRect.right() - ballRect.left();
    int overlapTop    = ballRect.bottom() - saucerRect.top();
    int overlapBottom = saucerRect.bottom() - ballRect.top();

    // 2. Выбираем ось с минимальным перекрытием
    int minOverlap = std::min({overlapLeft, overlapRight, overlapTop, overlapBottom});
    if (minOverlap == overlapLeft || minOverlap == overlapRight)
        ballVel.setX(-ballVel.x());
    else
        ballVel.setY(-ballVel.y());

    // 3. Минимальная скорость, чтобы избежать "залипания"
    if (abs(ballVel.x()) < 2) ballVel.setX(ballVel.x() > 0 ? 2 : -2);
    if (abs(ballVel.y()) < 2) ballVel.setY(ballVel.y() > 0 ? 2 : -2);

    pBall->setVelocity(ballVel);

    // 4. Разводим объекты, чтобы они больше не пересекались
    // Выбираем направление разведения по той же оси, что и отскок
    QPoint separation(0,0);
    if (minOverlap == overlapLeft)
        separation.setX(-(overlapLeft + 1));
    else if (minOverlap == overlapRight)
        separation.setX(overlapRight + 1);
    else if (minOverlap == overlapTop)
        separation.setY(-(overlapTop + 1));
    else if (minOverlap == overlapBottom)
        separation.setY(overlapBottom + 1);

    if (m_saucerHitSound && m_saucerHitSound->isLoaded())
    {
        m_saucerHitSound->play();
    }

    pBall->setPosition(ballRect.translated(separation));
}

void Game::createNewLevel(Sprite* pSpriteHitter)
{
    m_solidOnlyHits = 0;

    resetBallAcceleration();
    m_particles.clear();

    // Отменить респавн и удалить врага
    if (m_enemyRespawnTimer->isActive())
        m_enemyRespawnTimer->stop();

    removeEnemy();

    // Сброс эффекта зелёного бонуса (если активен)
    if (m_paddleBonusActive)
        resetPaddleWidth();
    if (m_fastBallActive)
        disableFastBall();

    pSpriteHitter->kill();
    // Очистка мячей, блоков, бонусов, врага и бомб
    m_game_engine->cleanupSprites(m_pixmap_ball);
    m_game_engine->cleanupSprites(m_pixmap_ball_fast);
    m_game_engine->cleanupSprites(m_pixmap_block);
    m_game_engine->cleanupSprites(m_pixmap_block_blue);
    m_game_engine->cleanupSprites(m_pixmap_block_2hit);
    m_game_engine->cleanupSprites(m_pixmap_block_damaged);
    m_game_engine->cleanupSprites(m_pixmap_block_solid);
    m_game_engine->cleanupSprites(m_pixmap_block_solid_flash);
    m_game_engine->cleanupSprites(m_pixmap_bonus_red_star);
    m_game_engine->cleanupSprites(m_pixmap_bonus_green_star);
    m_game_engine->cleanupSprites(m_pixmap_bonus_blue_star);
    m_game_engine->cleanupSprites(m_pixmap_bonus_life);
    m_game_engine->cleanupSprites(m_pixmap_bat);
    m_game_engine->cleanupSprites(m_pixmap_missile_bat);

    // Обнуляем массив указателей на мячи
    for (int i = 0; i < BALLS; ++i)
        m_sprite_ball[i] = nullptr;

    // Сброс тарелки для нового уровня
    if (m_sprite_saucer)
    {
        m_sprite_saucer->setPosition(m_width_wnd / 2, BLOCK_SIZE.height() * 2);
        m_sprite_saucer->setVelocity(3, 1);
    }

    // Увеличиваем уровень и создаём новый
    next_level = true;
    ++m_level;
    createLevel();

    // Перемещаем ракетку в центр (если она существует)
    m_sprite_paddle->setPosition(m_width_wnd/2 - m_sprite_paddle->getWidth()/2, PADDLE_Y);

    // создаём мяч и запускаем его через 1.5 секунды
    createBall();
    m_ballLaunched = false;

    QPointer<Game> self(this);
    float velX = m_vel_x;
    float velY = m_vel_y;
    QTimer::singleShot(1500, this, [self, velX, velY]()
    {
        if (self.isNull()) return;
        for (auto it = self->m_game_engine->begin(); it != self->m_game_engine->end(); ++it)
        {
            if ((*it)->getPixmap() == self->m_pixmap_ball)
            {
                (*it)->setVelocity(self->random(-velX, velX), -velY);
            }
        }
        self->next_level = false;
        self->m_ballLaunched = true;
    });
}

void Game::checkRandomBonus(Sprite* pSpriteHitter)
{
    if (!pSpriteHitter)
        return;

    constexpr int BONUS_CHANCE_PERCENT = 10; // 10% шанс выпадения бонуса
    if (random(0, 99) >= BONUS_CHANCE_PERCENT)
        return;

    // Веса бонусов (сумма не обязательно 100, используем пропорции)
    struct BonusOption
    {
        BonusType type;
        int weight;
    };

    static const std::vector<BonusOption> options =
    {
        { BONUS_RED_STAR,   25 },   // 25%
        { BONUS_GREEN_STAR, 25 },   // 25%
        { BONUS_BLUE_STAR,  25 },   // 25%
        { BONUS_LIFE,       25 }    // 25%
    };

    int totalWeight = 0;
    for (const auto& opt : options)
    {
        totalWeight += opt.weight;
    }

    int r = random(0, totalWeight - 1);
    BonusType selectedType = options[0].type;
    int accumulated = 0;

    for (const auto& opt : options)
    {
        if (r < accumulated + opt.weight)
        {
            selectedType = opt.type;
            break;
        }
        accumulated += opt.weight;
    }

    const int FALL_SPEED = 2;

    Sprite* bonus = new Sprite(*m_bonusPixmaps[selectedType], m_bounds, BA_DIE, this);
    bonus->setPosition(pSpriteHitter->getPosition().topLeft());
    bonus->setVelocity(0, FALL_SPEED);
    bonus->setNumFrames(8);
    bonus->setFrameDelay(4);
    m_game_engine->addSprite(bonus);
}

void Game::collisBallBricks(Sprite* pSpriteHitter, Sprite* pSpriteHittee)
{
    if (next_level)
        return;

    const QPixmap& blockPix = pSpriteHittee->getPixmap();
    bool isSolid = (blockPix == m_pixmap_block_solid);

    // пробиваем любые не-solid блоки без отскока
    if (m_fastBallActive && !isSolid)
    {
        // Уничтожаем блок (даже 2-hit или damaged – пробивается сразу)
        checkRandomBonus(pSpriteHitter);
        pSpriteHittee->kill();
        --m_count_blocks;

        triggerShake(2.0f, SHAKE_FRAMES_DEFAULT);
        spawnBlockParticles(pSpriteHittee->getPosition(),
                            blockColorFor(blockPix), 10);

        m_speedAccel = qMin(m_speedAccel + SPEED_ACCEL_PER_BLOCK, SPEED_ACCEL_MAX);

        if (m_blockHitSound && m_blockHitSound->isLoaded())
        {
            m_blockHitSound->play();
        }

        if (m_count_blocks == 0)
            createNewLevel(pSpriteHitter);

        return;  // мяч продолжает полёт, скорость не меняем
    }

    // Обычная логика отскока (или для solid блоков)
    QRect rect_brick(pSpriteHittee->getPosition().x(), pSpriteHittee->getPosition().y(),
                     pSpriteHittee->getWidth(), pSpriteHittee->getHeight());

    QPoint topPosBall = QPoint(pSpriteHitter->getPosition().x(), pSpriteHitter->getPosition().y()) +
                        QPoint(pSpriteHitter->getWidth()/2, 0);
    QPoint bottomPosBall = QPoint(pSpriteHitter->getPosition().x(), pSpriteHitter->getPosition().y()) +
                           QPoint(pSpriteHitter->getWidth()/2, pSpriteHitter->getHeight());
    QPoint leftPosBall = QPoint(pSpriteHitter->getPosition().x(), pSpriteHitter->getPosition().y()) +
                         QPoint(0, pSpriteHitter->getHeight()/2);
    QPoint rightPosBall = QPoint(pSpriteHitter->getPosition().x(), pSpriteHitter->getPosition().y()) +
                          QPoint(pSpriteHitter->getWidth(), pSpriteHitter->getHeight()/2);

    bool collided = false;

    if (rect_brick.contains(leftPosBall) && pSpriteHitter->getVelocity().x() < 0)
    {
        pSpriteHitter->setVelocity(-pSpriteHitter->getVelocity().x(),
                                   pSpriteHitter->getVelocity().y());
        collided = true;
    }
    if (rect_brick.contains(rightPosBall) && pSpriteHitter->getVelocity().x() > 0)
    {
        pSpriteHitter->setVelocity(-pSpriteHitter->getVelocity().x(),
                                   pSpriteHitter->getVelocity().y());
        collided = true;
    }
    if (rect_brick.contains(topPosBall) && pSpriteHitter->getVelocity().y() < 0)
    {
        pSpriteHitter->setVelocity(pSpriteHitter->getVelocity().x(),
                                   -pSpriteHitter->getVelocity().y());
        collided = true;
    }
    if (rect_brick.contains(bottomPosBall) && pSpriteHitter->getVelocity().y() > 0)
    {
        pSpriteHitter->setVelocity(pSpriteHitter->getVelocity().x(),
                                   -pSpriteHitter->getVelocity().y());
        collided = true;
    }

    // Обновляем счётчик "скучных" столкновений
    if (isSolid)
    {
        ++m_solidOnlyHits;
    }
    else
    {
        m_solidOnlyHits = 0;  // касание обычного блока — сбрасываем
    }

    if (collided)
    {
        // Мерцание для неразрушимого блока (solid)
        if (isSolid)
        {
            // Воспроизводим звук
            if (!m_solidBlockHitSound->isLoaded())
            {
                qWarning() << "Sound not loaded! Error:" << m_solidBlockHitSound->Error;
            }
            else
            {
                m_solidBlockHitSound->play();
            }

            // Сохраняем оригинальную текстуру
            QPixmap originalPix = pSpriteHittee->getPixmap();
            // Заменяем на текстуру-вспышку
            pSpriteHittee->setPixmap(m_pixmap_block_solid_flash);
            // Через 100 мс возвращаем оригинал
            QPointer<Sprite> safeHittee = pSpriteHittee;
            QTimer::singleShot(100, this, [safeHittee, originalPix]()
            {
                if (!safeHittee.isNull())
                {
                    safeHittee->setPixmap(originalPix);
                }
                else
                {
                    qDebug() << "Solid block was deleted before timer fired";
                }
            });
        }

        // Применяем возмущение ТОЛЬКО если счётчик превысил лимит
        if (isSolid && m_solidOnlyHits >= SOLID_HIT_LIMIT)
        {
            QPoint vel = pSpriteHitter->getVelocity();

            // Увеличенное возмущение ±2
            int dx = (random(0, 2) - 1) * 2;  // -2, 0, 2
            int dy = (random(0, 2) - 1) * 2;

            if (vel.x() != 0)
                vel.setX(vel.x() + dx);
            if (vel.y() != 0)
                vel.setY(vel.y() + dy);

            pSpriteHitter->setVelocity(vel);

            // Сбрасываем счётчик, чтобы не применять возмущение повторно
            m_solidOnlyHits = 0;
        }

        // Ограничиваем скорость после отскока
        QPoint vel = pSpriteHitter->getVelocity();
        const int speedCap = effectiveMaxBallSpeed();
        vel.setX(qBound(-speedCap, vel.x(), speedCap));
        vel.setY(qBound(-speedCap, vel.y(), speedCap));

        if (vel.x() == 0 && vel.y() != 0)
            vel.setX((random(0, 1) == 0) ? 2 : -2);
        if (vel.y() == 0 && vel.x() != 0)
            vel.setY((random(0, 1) == 0) ? 2 : -2);
        pSpriteHitter->setVelocity(vel);

        // Обработка типов блоков (только если не solid)
        if (!isSolid)
        {
            if (blockPix == m_pixmap_block_2hit)
            {
                pSpriteHittee->setPixmap(m_pixmap_block_damaged);
            }
            else if (blockPix == m_pixmap_block_damaged)
            {
                checkRandomBonus(pSpriteHitter);
                pSpriteHittee->kill();
                --m_count_blocks;

                triggerShake(2.0f, SHAKE_FRAMES_DEFAULT);
                spawnBlockParticles(pSpriteHittee->getPosition(),
                                    blockColorFor(blockPix), 14);

                m_speedAccel = qMin(m_speedAccel + SPEED_ACCEL_PER_BLOCK, SPEED_ACCEL_MAX);
            }
            else if (blockPix == m_pixmap_block || blockPix == m_pixmap_block_blue)
            {
                checkRandomBonus(pSpriteHitter);
                pSpriteHittee->kill();
                --m_count_blocks;

                triggerShake(2.0f, SHAKE_FRAMES_DEFAULT);
                spawnBlockParticles(pSpriteHittee->getPosition(),
                                    blockColorFor(blockPix), 14);

                m_speedAccel = qMin(m_speedAccel + SPEED_ACCEL_PER_BLOCK, SPEED_ACCEL_MAX);
            }

            if (m_blockHitSound && m_blockHitSound->isLoaded())
            {
                m_blockHitSound->play();
            }
        }

        if (m_count_blocks == 0)
        {
            createNewLevel(pSpriteHitter);
        }
    }
}

void Game::addEnemy()
{
    if (m_enemyExists)
    {
        return;
    }

    QRect rcBounds = QRect(BALL_MARGIN_LEFT,
                           BLOCK_SIZE.height() * 2 - UP_MARGIN,
                           WINDOW_WIDTH - BALL_MARGIN_RIGHT,
                           100);

    m_sprite_enemy = new EnemySprite(this, m_pixmap_bat, m_pixmap_missile_bat,
                                           rcBounds, BA_BOUNCE);
    m_sprite_enemy->setNumFrames(4);
    m_sprite_enemy->setFrameDelay(8);

    // Начальная позиция: не слишком близко к краям (отступ 20 пикселей)
    int margin = 20;
    int maxX = rcBounds.right() - m_sprite_enemy->getWidth() - margin;
    if (maxX < margin) maxX = margin + 10;
    int startX = margin + rand() % (maxX - margin + 1);
    int startY = rand() % 100 + 10; // небольшой отступ сверху
    m_sprite_enemy->setPosition(startX, startY);

    // Горизонтальная скорость: всегда ненулевая (от -3 до 3, исключая 0)
    int vx = 0;
    while (vx == 0)
    {
        vx = (rand() % 7) - 3; // диапазон -3..3
    }
    // Вертикальная скорость: может быть нулевой, но лучше тоже задать небольшую
    int vy = (rand() % 5) - 2; // -2..2 (может быть 0)
    if (vy == 0)
        vy = (rand() % 2 == 0) ? 1 : -1; // чтобы двигался по вертикали хоть немного

    m_sprite_enemy->setVelocity(vx, vy);

    m_game_engine->addSprite(m_sprite_enemy);

    m_enemyExists = true;
}

int Game::countBalls() const
{
    int count = 0;
    for (auto it = m_game_engine->begin(); it != m_game_engine->end(); ++it)
    {
        const QPixmap& p = (*it)->getPixmap();
        if (p == m_pixmap_ball || p == m_pixmap_ball_fast)
            ++count;
    }
    return count;
}

bool Game::isGameActive() const
{
    return !m_pause && !next_level && m_ballLaunched;
}

void Game::loseLife()
{
    --m_num_lives;

    m_solidOnlyHits = 0;

    resetBallAcceleration();
    m_particles.clear();

    if (m_num_lives == 0)
    {
        m_game_over = true;
        return;
    }

    // 1. Отменить любой запланированный респавн врага
    if (m_enemyRespawnTimer->isActive())
        m_enemyRespawnTimer->stop();

    // Удаляем все мячи (обычные и быстрые)
    m_game_engine->cleanupSprites(m_pixmap_ball);
    m_game_engine->cleanupSprites(m_pixmap_ball_fast);

    // Очищаем бонусы (звёзды)
    m_game_engine->cleanupSprites(m_pixmap_bonus_red_star);
    m_game_engine->cleanupSprites(m_pixmap_bonus_green_star);
    m_game_engine->cleanupSprites(m_pixmap_bonus_blue_star);
    m_game_engine->cleanupSprites(m_pixmap_bonus_life);

    // Удаляем бомбы (врага оставляем, но если он есть, он будет удалён ниже)
    m_game_engine->cleanupSprites(m_pixmap_missile_bat);

    // Сброс активных бонусов
    if (m_paddleBonusActive)
        resetPaddleWidth();
    if (m_fastBallActive)
        disableFastBall();

    // Обнуляем массив указателей на мячи
    for (int i = 0; i < BALLS; ++i)
        m_sprite_ball[i] = nullptr;

    m_sprite_paddle->kill();

    m_paddle_bounds = QRect(PADDLE_MARGIN_LEFT,
                            BLOCK_SIZE.height() * 2 - UP_MARGIN,
                            m_width_wnd - PADDLE_MARGIN_RIGHT,
                            m_height_wnd);

    m_sprite_paddle = new Sprite(m_pixmap_paddle, m_paddle_bounds, BA_STOP, this);
    m_sprite_paddle->setPosition(m_width_wnd/2 - m_sprite_paddle->getWidth()/2, PADDLE_Y);
    m_game_engine->addSprite(m_sprite_paddle);

    // Создаём новый мяч на ракетке
    createBall();
    m_ballLaunched = false;

    // Запускаем таймер для старта мяча через 1.5 сек
    QPointer<Game> self(this);
    float velX = m_vel_x;
    float velY = m_vel_y;
    QTimer::singleShot(1500, this, [self, velX, velY]()
    {
        if (self.isNull()) return;
        for (auto it = self->m_game_engine->begin(); it != self->m_game_engine->end(); ++it)
        {
            if ((*it)->getPixmap() == self->m_pixmap_ball)
            {
                (*it)->setVelocity(self->random(-velX, velX), -velY);
            }
        }
        self->next_level = false;
        self->m_ballLaunched = true;
    });

    scheduleEnemyRespawn(2000);
}

int Game::effectiveMaxBallSpeed() const
{
    return static_cast<int>(m_currentMaxBallSpeed + m_speedAccel);
}

double Game::effectiveBaseBallSpeed() const
{
    return static_cast<double>(BALL_SPEED) * 1.25 + m_speedAccel;
}

void Game::resetBallAcceleration()
{
    m_speedAccel = 0.0f;
}

QColor Game::blockColorFor(const QPixmap &pix) const
{
    if (pix == m_pixmap_block_blue)
        return QColor( 90, 150, 230);
    if (pix == m_pixmap_block_2hit)
        return QColor(200,  90,  70);
    if (pix == m_pixmap_block_damaged)
        return QColor(150,  70,  60);
    if (pix == m_pixmap_block)
        return QColor(190, 190, 210);

    return QColor(220, 220, 220);
}

void Game::spawnBlockParticles(const QRect &blockRect, const QColor &color, int count)
{
    const QPointF center(blockRect.center().x(), blockRect.center().y());

    // Ускоренный мяч → более «энергичный» разлёт
    const double energyBoost = 1.0 + m_speedAccel * 0.25;

    for (int i = 0; i < count; ++i)
    {
        Particle pt;
        pt.pos = center;
        pt.pos.rx() += random(-3, 3);   // лёгкий разброс, чтобы не слипались
        pt.pos.ry() += random(-3, 3);

        // Радиальный разлёт
        const double angle = random(0, 359) * M_PI / 180.0;
        const double speed = (random(15, 35) / 10.0) * energyBoost;   // 1.5..3.5 * boost
        pt.vel = QPointF(std::cos(angle) * speed, std::sin(angle) * speed);

        pt.color   = color;
        pt.size    = static_cast<float>(random(2, 5));
        pt.life    = static_cast<float>(random(18, 30));
        pt.maxLife = pt.life;

        m_particles.append(pt);
    }

    // Обрезка при переполнении (важно для fast-ball, который пробивает
    // несколько блоков в одном кадре)
    while (m_particles.size() > MAX_PARTICLES)
        m_particles.removeFirst();
}

void Game::updateParticles()
{
    const float GRAVITY = 0.35f;   // пикселей/кадр²
    const float DRAG    = 0.97f;   // лёгкое торможение

    for (int i = m_particles.size() - 1; i >= 0; --i)
    {
        Particle& pt = m_particles[i];

        pt.vel.setY(pt.vel.y() + GRAVITY);
        pt.vel *= DRAG;

        pt.pos += pt.vel;
        pt.life -= 1.0f;

        if (pt.life <= 0.0f)
            m_particles.removeAt(i);
    }
}

void Game::drawParticles(QPainter *p)
{
    if (m_particles.isEmpty())
        return;

    for (const Particle& pt : m_particles)
    {
        const float t     = pt.life / pt.maxLife;             // 1 → 0
        const int   alpha = static_cast<int>(qBound(0.0f, t * 255.0f, 255.0f));

        QColor c = pt.color;
        c.setAlpha(alpha);

        // Квадратики без сглаживания — в стиле пиксель-арта остальных спрайтов
        p->fillRect(QRectF(pt.pos.x() - pt.size * 0.5f,
                           pt.pos.y() - pt.size * 0.5f,
                           pt.size, pt.size),
                    c);
    }
}

void Game::spriteDying(Sprite* pSprite)
{
    // Определяем, что именно умирает
    const QPixmap& pix = pSprite->getPixmap();
    bool isBall = (pix == m_pixmap_ball || pix == m_pixmap_ball_fast);
    if (!isBall)
        return;

    // Обнуляем указатель в массиве мячей
    for (int i = 0; i < BALLS; ++i)
    {
        if (m_sprite_ball[i] == pSprite)
        {
            m_sprite_ball[i] = nullptr;
            break;
        }
    }

    // Уменьшаем счётчик мячей (не вызывая countSprites)
    // Но лучше вести учёт при добавлении/удалении мячей.
    // Пока используем countSprites для простоты, но запоминаем результат.
    int ballsLeft = countBalls() - 1; // текущий мяч ещё не удалён из контейнера

    if (ballsLeft == 0)  // был последний мяч
    {
        loseLife();
        return;
    }
}

void Game::handleKeys(bool left, bool right, bool pause)
{
    m_left = left;
    m_right = right;
    m_pause = pause;
}

void Game::processKeys()
{
    const int ACCELERATION = 2;   // шаг ускорения (было 1)
    const int MAX_SPEED = PADDLE_MAX_SPEED; // например, 8

    QPoint ptVelocity = m_sprite_paddle->getVelocity();

    // Обрабатываем обе клавиши: если нажаты обе – скорость = 0 (нейтрально)
    if (m_left && m_right)
    {
        ptVelocity.setX(0);
    }
    else if (m_left)
    {
        ptVelocity.setX(qMax(ptVelocity.x() - ACCELERATION, -MAX_SPEED));
    }
    else if (m_right)
    {
        ptVelocity.setX(qMin(ptVelocity.x() + ACCELERATION, MAX_SPEED));
    }
    else
    {
        // Клавиши не нажаты – мгновенная остановка (можно оставить или добавить трение)
        ptVelocity.setX(0);
    }

    m_sprite_paddle->setVelocity(ptVelocity);
}

// Returns a random number in [low, high].
int Game::random(int low, int high)
{
    if (low > high)
    {
        qWarning() << "random: invalid range" << low << high;
        return low;
    }

    int range = high - low + 1;

    if (range <= 0)
        return low;

    return low + rand() % range;
}

void Game::initRandomGenerator()
{
    auto seed = QTime::currentTime().msecsSinceStartOfDay();
    QRandomGenerator::securelySeeded().seed(seed);
}

bool Game::loadTextures()
{
    bool success = true;

    auto loadPixmap = [&success](const QString& path) -> QPixmap
    {
        QPixmap pixmap(path);
        if (pixmap.isNull())
        {
            qWarning() << "Failed to load:" << path;
            success = false;
        }
        return pixmap;
    };

    m_pixmap_paddle = loadPixmap(":/images/paddle.png");
    m_pixmap_wall_h = loadPixmap(":/images/wall_hor.png");
    m_pixmap_wall_v = loadPixmap(":/images/wall_ver.png");
    m_pixmap_block = loadPixmap(":/images/block.png");
    m_pixmap_block_blue = loadPixmap(":/images/block_blue.png");
    m_pixmap_ball = loadPixmap(":/images/ball.png");
    m_pixmap_ball_fast = loadPixmap(":/images/ball_fast.png");
    m_pixmap_game_over = loadPixmap(":/images/game_over.png");
    m_pixmap_win = loadPixmap(":/images/win.png");
    m_pixmap_pause = loadPixmap(":/images/pause.png");
    m_pixmap_bonus_red_star = loadPixmap(":/images/star1.png");
    m_pixmap_bonus_green_star.load(":/images/green_star.png");
    m_pixmap_bonus_blue_star.load(":/images/blue_star.png");
    m_pixmap_block_2hit = loadPixmap(":/images/block_2hit.png");
    m_pixmap_block_damaged = loadPixmap(":/images/block_damaged.png");
    m_pixmap_block_solid = loadPixmap(":/images/block_solid.png");
    m_pixmap_block_solid_flash = loadPixmap(":/images/block_solid_flash.png");
    m_pixmap_saucer = loadPixmap(":/images/saucer.bmp");

    m_pixmap_bat = loadPixmap(":/images/bat.png");
    m_pixmap_bat.setMask(m_pixmap_bat.createMaskFromColor(QColor(0,0,0)));

    m_pixmap_missile_bat = loadPixmap(":/images/TMissile.bmp");
    m_pixmap_missile_bat.setMask(m_pixmap_missile_bat.createMaskFromColor(QColor(252,0,252)));

    m_pixmap_explosion = loadPixmap(":/images/LgExplosion.bmp");
    m_pixmap_explosion.setMask(m_pixmap_explosion.createMaskFromColor(QColor(252,0,252)));

    m_pixmap_bonus_life = loadPixmap(":/images/life_star.png");

    // Масштабирование с правильными параметрами
    scaleTextures();

    return success;
}

void Game::scaleTextures()
{
    // Масштабируем с отключенным сглаживанием для четкости
    auto scaleFast = [](QPixmap& pix, const QSize& size)
    {
        if (!pix.isNull())
        {
            pix = pix.scaled(size, Qt::IgnoreAspectRatio, Qt::FastTransformation);
        }
    };

    scaleFast(m_pixmap_paddle_sm, PADDLE_SMALL);
    scaleFast(m_pixmap_block, BLOCK_SIZE);
    scaleFast(m_pixmap_block_blue, BLOCK_SIZE);
    scaleFast(m_pixmap_ball, BALL_SIZE);
    scaleFast(m_pixmap_block_2hit, BLOCK_SIZE);
    scaleFast(m_pixmap_block_damaged, BLOCK_SIZE);
    scaleFast(m_pixmap_block_solid, BLOCK_SIZE);
    scaleFast(m_pixmap_block_solid_flash, BLOCK_SIZE);
    scaleFast(m_pixmap_ball_fast, BALL_SIZE);

    // Маленькая версия платформы
    if (!m_pixmap_paddle.isNull())
    {
        m_pixmap_paddle_sm = m_pixmap_paddle.scaled(PADDLE_SMALL.width(), PADDLE_SMALL.height(),
                                                    Qt::IgnoreAspectRatio, Qt::FastTransformation);
    }
}

void Game::setupMask()
{
    if (!m_pixmap_ball.isNull())
    {
        QColor black(0, 0, 0);
        QBitmap mask = m_pixmap_ball.createMaskFromColor(black);
        m_pixmap_ball.setMask(mask);
    }

    if (!m_pixmap_saucer.isNull())
    {
        QColor madjenta(255, 0, 255);
        QBitmap mask = m_pixmap_saucer.createMaskFromColor(madjenta);
        m_pixmap_saucer.setMask(mask);
    }
}

void Game::setAllBallsPixmap(bool fast)
{
    QPixmap& target = fast ? m_pixmap_ball_fast : m_pixmap_ball;
    for (int i = 0; i < BALLS; ++i)
    {
        if (m_sprite_ball[i])
        {
            m_sprite_ball[i]->setPixmap(target);
            // Обновляем коллизию, имитируя перемещение на то же место
            QRect pos = m_sprite_ball[i]->getPosition();
            m_sprite_ball[i]->setPosition(pos);
        }
    }
}

void Game::updateSaucer()
{
    if (!m_sprite_saucer)
        return;

    auto isBlock = [&](Sprite* s) -> bool
    {
        if (!s)
            return false;

        QPixmap pix = s->getPixmap();
        return (pix == m_pixmap_block ||
                pix == m_pixmap_block_blue ||
                pix == m_pixmap_block_2hit ||
                pix == m_pixmap_block_damaged ||
                pix == m_pixmap_block_solid);
    };

    QRect saucerRect = m_sprite_saucer->getPosition();
    QPoint velocity = m_sprite_saucer->getVelocity();

    // ========== 1. Выбор случайной цели (каждую секунду) ==========
    static QPoint targetPoint(0, 0);
    static int targetTicks = 0;
    targetTicks++;
    // Меняем цель каждые 60 кадров (≈1 секунда) или если уже почти достигли
    bool reached = (abs(targetPoint.x() - saucerRect.center().x()) < 10 &&
                    abs(targetPoint.y() - saucerRect.center().y()) < 10);
    if (targetTicks > 60 || reached)
    {
        targetTicks = 0;
        // Случайная точка внутри игровых границ
        targetPoint.setX(m_bounds.left() + 20 + rand() % (m_bounds.width() - 40));
        targetPoint.setY(m_bounds.top()  + 20 + rand() % (m_bounds.height() - 40));
    }

    // Вычисляем желаемое направление к цели
    int dxToTarget = targetPoint.x() - saucerRect.center().x();
    int dyToTarget = targetPoint.y() - saucerRect.center().y();
    int desiredX = (dxToTarget > 0) ? 1 : (dxToTarget < 0) ? -1 : 0;
    int desiredY = (dyToTarget > 0) ? 1 : (dyToTarget < 0) ? -1 : 0;

    // Плавно меняем скорость в сторону цели (максимум ±1 за кадр)
    if (velocity.x() < desiredX) velocity.setX(velocity.x() + 1);
    if (velocity.x() > desiredX) velocity.setX(velocity.x() - 1);
    if (velocity.y() < desiredY) velocity.setY(velocity.y() + 1);
    if (velocity.y() > desiredY) velocity.setY(velocity.y() - 1);

    // ========== 2. Поиск ближайшего блока ==========
    int centerX = saucerRect.center().x();
    int centerY = saucerRect.center().y();
    int closestDx = 0, closestDy = 0;
    int minDistance = 10000;

    for (auto it = m_game_engine->begin(); it != m_game_engine->end(); ++it)
    {
        Sprite* sprite = *it;
        if (!sprite || sprite == m_sprite_saucer)
            continue;
        if (!isBlock(sprite))
            continue;

        QRect blockRect = sprite->getPosition();
        int blockCenterX = blockRect.center().x();
        int blockCenterY = blockRect.center().y();
        int dx = centerX - blockCenterX;
        int dy = centerY - blockCenterY;
        int dist = abs(dx) + abs(dy);

        if (dist < minDistance)
        {
            minDistance = dist;
            closestDx = dx;
            closestDy = dy;
        }
    }

    // ========== 3. Уклонение от близкого блока (плавное) ==========
    const int THRESHOLD = 70;
    if (minDistance < THRESHOLD)
    {
        if (abs(closestDx) < THRESHOLD)
        {
            if (closestDx < 0)
                velocity.setX(qMax(velocity.x() - 1, -6));
            else
                velocity.setX(qMin(velocity.x() + 1, 6));
        }
        if (abs(closestDy) < THRESHOLD)
        {
            if (closestDy < 0)
                velocity.setY(qMax(velocity.y() - 1, -6));
            else
                velocity.setY(qMin(velocity.y() + 1, 6));
        }
    }

    // ========== 4. Отталкивание от границ экрана ==========
    if (saucerRect.left() < m_bounds.left() && velocity.x() < 0)
        velocity.setX(1);
    if (saucerRect.right() > m_bounds.right() && velocity.x() > 0)
        velocity.setX(-1);
    if (saucerRect.top() < m_bounds.top() && velocity.y() < 0)
        velocity.setY(1);
    if (saucerRect.bottom() > m_bounds.bottom() && velocity.y() > 0)
        velocity.setY(-1);

    // ========== 5. Гарантия минимальной скорости (чтобы не стоял) ==========
    if (abs(velocity.x()) < 1 && abs(velocity.y()) < 1)
    {
        // Задаём случайное маленькое движение
        velocity.setX((rand() % 3) - 1);  // -1,0,1
        velocity.setY((rand() % 3) - 1);
        // Если оба нуля – принудительно даём импульс
        if (velocity.x() == 0 && velocity.y() == 0)
        {
            velocity.setX(1);
            velocity.setY(0);
        }
    }

    // Ограничиваем максимальную скорость
    velocity.setX(qBound(-6, velocity.x(), 6));
    velocity.setY(qBound(-6, velocity.y(), 6));

    m_sprite_saucer->setVelocity(velocity);
}

bool Game::enemyExists() const
{
    return m_enemyExists;
}

void Game::triggerShake(float baseIntensity, int frames)
{
    // Сила зависит от накопленного ускорения мяча:
    // чем быстрее разогнан мяч, тем заметнее тряска.
    float amp = baseIntensity + m_speedAccel;
    amp = qBound(1.0f, amp, SHAKE_AMP_MAX);

    // Перезапускаем таймер, если новая тряска не слабее текущей
    if (amp >= m_shakeIntensity || m_shakeFrames == 0)
    {
        m_shakeIntensity = amp;
        m_shakeFrames    = frames;
    }
}

QPoint Game::currentShakeOffset()
{
    if (m_shakeFrames <= 0 || m_shakeIntensity < 0.5f)
        return QPoint(0, 0);

    int amp = qMax(1, static_cast<int>(std::round(m_shakeIntensity)));
    return QPoint(random(-amp, amp), random(-amp, amp));
}
