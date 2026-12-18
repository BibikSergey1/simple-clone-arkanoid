#include "widget.h"
#include "ui_widget.h"
#include <QPainter>
#include <QPaintEvent>
#include <QShowEvent>
#include <QDebug>
#include <QTime>
#include "game.h"


Widget::Widget(QWidget *parent)
    : QWidget(parent)
    , ui(new Ui_Widget)
    , m_left(false)
    , m_right(false)
    , m_pause(false)
    , m_contentWidth(WINDOW_WIDTH)
    , m_contentHeight(WINDOW_HEIGHT)
{
    ui->setupUi(this);
    resize(m_contentWidth, m_contentHeight);

    setStyleSheet("background-color: black;");

    m_timer_id = startTimer(16);

    auto* game = Game::getInstance();
    if (game)
    {
        game->gameInitialize(m_contentWidth, m_contentHeight);
        game->gameStart();
        qDebug() << "Game started";
    }
    else
    {
        qCritical() << "Failed to initialize game";
        close();
    }

    qDebug() << "Widget created, size:" << m_contentWidth << "x" << m_contentHeight;
}

Widget::~Widget()
{
    if (m_timer_id != 0)
    {
        killTimer(m_timer_id);
        m_timer_id = 0;
        qDebug() << "Timer stopped";
    }

    if (auto* game = Game::getInstance())
    {
        game->gameEnd();
        qDebug() << "Game ended";
    }
    else
    {
        qWarning() << "Game instance already destroyed";
    }
}

void Widget::showEvent(QShowEvent* event)
{
    QWidget::showEvent(event);

    if (auto* game = Game::getInstance())
    {
        game->gameActivate();
        qDebug() << "Game activated (widget shown)";
    }
}

void Widget::hideEvent(QHideEvent* event)
{
    QWidget::hideEvent(event);

    if (auto* game = Game::getInstance())
    {
        game->gameDeactivate();
        qDebug() << "Game deactivated (widget hidden)";
    }
}

void Widget::paintEvent(QPaintEvent *event)
{
    QWidget::paintEvent(event);

    static int frameCount = 0;
    static int fps = 0;
    static QTime lastTime = QTime::currentTime();

    frameCount++;

    if (lastTime.msecsTo(QTime::currentTime()) >= 1000)
    {
        fps = frameCount;
        frameCount = 0;
        lastTime = QTime::currentTime();
    }

    QPainter p(this);
    int side = qMin(width(), height());
    int x = ((width() - side)/2);
    int y = ((height() - side)/2);
    p.setViewport(x, y, side, side);
    p.setWindow(0, 0, m_contentWidth, m_contentHeight);

    if (auto* game = Game::getInstance())
    {
        p.save();
        const QPoint shake = game->currentShakeOffset();
        if (!shake.isNull())
            p.translate(shake);
        game->gamePaint(&p);
        p.restore();
    }

    // Для отладки.
    p.setPen(Qt::green);
    p.drawText(m_contentWidth - 80, 16, QString("FPS: %1").arg(fps));
}

void Widget::timerEvent(QTimerEvent *event)
{
    QWidget::timerEvent(event);

    if (event->timerId() != m_timer_id)
    {
        return;
    }

    if (m_pause)
    {
        update();
        return;
    }

    auto* game = Game::getInstance();
    if (!game)
    {
        killTimer(m_timer_id);
        m_timer_id = 0;
        return;
    }

    game->gameCycle();
    update();
}

void Widget::keyPressEvent(QKeyEvent *event)
{
    if (event->isAutoRepeat())
    {
        return;
    }

    bool changed = false;

    switch(event->key())
    {
    case Qt::Key_Left:
        m_left = true;
        changed = true;
        break;

    case Qt::Key_Right:
        m_right = true;
        changed = true;
        break;

    case Qt::Key_P:
    case Qt::Key_Pause:
        m_pause = !m_pause;
        changed = true;
        break;

    case Qt::Key_Escape:
        close();
        return;

    case Qt::Key_Space:
        Game::getInstance()->setBallLaunched(true);
        break;

    default:
        QWidget::keyPressEvent(event);
        return;
    }

    if (changed)
    {
        if (auto* game = Game::getInstance())
        {
            game->handleKeys(m_left, m_right, m_pause);
        }
    }
}

void Widget::keyReleaseEvent(QKeyEvent *event)
{
    if (event->isAutoRepeat())
    {
        return;
    }

    bool changed = false;

    switch(event->key())
    {
    case Qt::Key_Left:
        m_left = false;
        changed = true;
        break;

    case Qt::Key_Right:
        m_right = false;
        changed = true;
        break;

    default:
        QWidget::keyReleaseEvent(event);
        return;
    }

    if (changed)
    {
        if (auto* game = Game::getInstance())
        {
            game->handleKeys(m_left, m_right, m_pause);
        }
    }
}
