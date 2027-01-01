#include "RedPotCounter.h"

#include <algorithm>

namespace
{
    constexpr double kCalmSeconds = 1.2;
    constexpr int kCalmImages = 5;
    constexpr double kMovedPixels = 4.0;      // environ 1 cm
    constexpr double kCorrectionSeconds = 5.0;
}

void RedPotCounter::update(const std::vector<DetectedBall>& balls, bool personOnTable, double seconds)
{
    bool still = balls.size() == m_previous.size();
    for (const auto& ball : balls)
    {
        still = still && std::any_of(m_previous.begin(), m_previous.end(), [&](const DetectedBall& old) {
            return old.colorName == ball.colorName && cv::norm(old.pixelPosition - ball.pixelPosition) < kMovedPixels;
        });
    }
    m_previous = balls;

    if (!still || personOnTable)
    {
        m_calmFrames = 0;
        m_calmSince = seconds;
        m_upToDate = false;
        return;
    }
    ++m_calmFrames;
    if (m_upToDate || m_calmFrames < kCalmImages || seconds - m_calmSince < kCalmSeconds)
    {
        return;
    }
    m_upToDate = true;

    const int visible = static_cast<int>(std::count_if(balls.begin(), balls.end(),
        [](const DetectedBall& ball) { return ball.colorName == "Rouge"; }));
    if (m_baseline >= 0 && visible < m_baseline)
    {
        m_lastAmount = m_baseline - visible;
        m_lastDrop = seconds;
        m_potted += m_lastAmount;
    }
    else if (m_baseline >= 0 && visible > m_baseline && seconds - m_lastDrop < kCorrectionSeconds)
    {
        // La rouge n'etait que masquee : elle n'est pas empochee.
        const int back = std::min(m_lastAmount, visible - m_baseline);
        m_potted -= back;
        m_lastAmount -= back;
    }
    m_baseline = visible;
}

void RedPotCounter::reset()
{
    *this = RedPotCounter();
}

void RedPotCounter::rebase()
{
    m_baseline = -1;
    m_calmFrames = 0;
    m_lastAmount = 0;
    m_previous.clear();
    m_upToDate = false;
}
