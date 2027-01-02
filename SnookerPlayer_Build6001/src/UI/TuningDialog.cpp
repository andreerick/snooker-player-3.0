#include "TuningDialog.h"
#include "CameraSetup.h"
#include "LiveTableDialog.h"
#include "UiUtils.h"

#include <QCheckBox>
#include <QComboBox>
#include <QCoreApplication>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPainter>
#include <QPushButton>
#include <QRegularExpression>
#include <QRegularExpressionValidator>
#include <QSettings>
#include <QSignalBlocker>
#include <QTextStream>
#include <QTimer>
#include <QVBoxLayout>

#include <opencv2/imgcodecs.hpp>
#include <opencv2/videoio.hpp>

#include <algorithm>
#include <cmath>

using namespace TuningExercises;

namespace
{
    constexpr int kCountdownSeconds = 5;
    constexpr double kGoodDistanceCm = 0.5;

    QColor ballColor(const std::string& name)
    {
        if (name == "Blanche") return QColor("#ffffff");
        if (name == "Jaune") return QColor("#f5d100");
        if (name == "Verte") return QColor("#054a1d");
        if (name == "Marron") return QColor("#7a4014");
        if (name == "Bleue") return QColor("#1757c2");
        if (name == "Rose") return QColor("#f58fb0");
        if (name == "Noire") return QColor("#101010");
        if (name == "Rouge") return QColor("#c70f1a");
        return QColor("#888888");
    }

    QLineEdit* numberField(const QString& hint, const QString& pattern)
    {
        QLineEdit* field = new QLineEdit();
        field->setPlaceholderText(hint);
        field->setValidator(new QRegularExpressionValidator(QRegularExpression(pattern), field));
        field->setFixedWidth(190);
        return field;
    }

    double gap(const Found& a, const Found& b)
    {
        return std::hypot(a.x - b.x, a.y - b.y);
    }

    QString ballName(const Target& target)
    {
        QString name = QString::fromStdString(target.color);
        if (!target.label.empty()) name += " " + QString::fromStdString(target.label);
        return name;
    }
}

// Le billard vu de dessus, baulk a droite et bord jaune en haut : billes
// demandees, puis ce que la camera a vu.
class TuningTableView : public QWidget
{
public:
    explicit TuningTableView(QWidget* parent) : QWidget(parent)
    {
        setMinimumSize(700, 360);
    }

    void show(const TableDimensions& table, const std::vector<Target>& targets,
              const std::vector<std::optional<Match>>& matches, const std::vector<Found>& extras,
              bool ghostsOnly, const std::vector<Distance>& distances)
    {
        m_table = table;
        m_targets = targets;
        m_matches = matches;
        m_extras = extras;
        m_ghostsOnly = ghostsOnly;
        m_distances = distances;
        update();
    }

protected:
    void paintEvent(QPaintEvent*) override
    {
        const double length = m_table.playingLengthCm();
        const double width = m_table.playingWidthCm();
        const double margin = 12.0; // bande + bois
        const double scale = std::min(this->width() / (length + 2 * margin), this->height() / (width + 2 * margin));
        const double left = (this->width() - length * scale) / 2.0;
        const double top = (this->height() - width * scale) / 2.0;
        auto point = [&](double x, double y) { return QPointF(left + (length - x) * scale, top + y * scale); };

        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing);
        const QRectF cloth(left, top, length * scale, width * scale);
        const double cushion = m_table.cushionWidthMm / 10.0 * scale;
        painter.setPen(Qt::NoPen);
        painter.setBrush(QColor("#5a3a20"));
        painter.drawRect(cloth.adjusted(-margin * scale, -margin * scale, margin * scale, margin * scale));
        painter.setBrush(QColor("#2a6e34"));
        painter.drawRect(cloth.adjusted(-cushion, -cushion, cushion, cushion));
        painter.setBrush(QColor("#3d9148"));
        painter.drawRect(cloth);
        painter.setBrush(QColor("#0a0a0a"));
        for (const double x : { 0.0, length / 2.0, length })
            for (const double y : { 0.0, width })
                painter.drawEllipse(point(x, y), 5.0 * scale, 5.0 * scale);

        painter.setPen(QPen(QColor(255, 255, 255, 160), 1.5));
        painter.setBrush(Qt::NoBrush);
        painter.drawLine(point(73.7, 0), point(73.7, width));
        const QPointF centre = point(73.7, width / 2.0);
        const double d = 29.2 * scale;
        painter.drawArc(QRectF(centre.x() - d, centre.y() - d, 2 * d, 2 * d), -90 * 16, 180 * 16);

        const double radius = std::max(7.0, 2.625 * scale);
        QFont font = painter.font();
        font.setBold(true);
        font.setPixelSize(14);
        painter.setFont(font);

        // Les billes a mesurer au metre sont reliees par un trait jaune.
        painter.setPen(QPen(QColor("#f5d100"), 2.0, Qt::DashLine));
        for (const Distance& distance : m_distances)
        {
            painter.drawLine(point(m_targets[distance.first].x, m_targets[distance.first].y),
                             point(m_targets[distance.second].x, m_targets[distance.second].y));
        }

        for (size_t i = 0; i < m_targets.size(); ++i)
        {
            const Target& target = m_targets[i];
            const QPointF place = point(target.x, target.y);
            painter.setPen(QPen(Qt::white, 1.0));
            painter.setBrush(ballColor(target.color));
            painter.drawEllipse(place, radius, radius);
            if (!target.label.empty())
            {
                painter.drawText(place + QPointF(radius + 2, -radius), QString::fromStdString(target.label));
            }

            if (m_ghostsOnly || i >= m_matches.size() || !m_matches[i]) continue;
            const Match& match = *m_matches[i];
            painter.setBrush(Qt::NoBrush);
            if (!match.seen)
            {
                painter.setPen(QPen(QColor("#ff3b30"), 2.5, Qt::DashLine));
                painter.drawEllipse(place, radius + 7, radius + 7);
            }
            else
            {
                const bool right = match.found.color == target.color;
                painter.setPen(QPen(right ? QColor("#ffffff") : QColor("#ff3b30"), 2.0));
                painter.drawEllipse(point(match.found.x, match.found.y), radius + 5, radius + 5);
            }
        }

        painter.setBrush(Qt::NoBrush);
        for (const Found& extra : m_extras)
        {
            const QPointF place = point(extra.x, extra.y);
            painter.setPen(QPen(QColor("#ff3b30"), 2.5));
            painter.drawEllipse(place, radius + 5, radius + 5);
            painter.drawText(place + QPointF(radius + 6, 5), "?");
        }

        painter.setPen(Qt::white);
        painter.drawText(cloth.adjusted(8, 0, -8, -6), Qt::AlignBottom | Qt::AlignLeft, "NOIRE");
        painter.drawText(cloth.adjusted(8, 0, -8, -6), Qt::AlignBottom | Qt::AlignRight, "BAULK");
    }

private:
    TableDimensions m_table;
    std::vector<Target> m_targets;
    std::vector<std::optional<Match>> m_matches;
    std::vector<Found> m_extras;
    bool m_ghostsOnly = false;
    std::vector<Distance> m_distances;
};

TuningDialog::TuningDialog(QWidget* parent)
    : QDialog(parent)
{
    setWindowTitle("Exercices de reglage");
    setStyleSheet(
        "QDialog { background-color: #000000; } QLabel, QCheckBox { color: #f5f5f5; font-size: 14px; }"
        "QComboBox { background-color: #111316; color: #f5f5f5;"
        "border: 1px solid #2a2d31; border-radius: 4px; padding: 4px; font-size: 14px; }"
        "QComboBox QAbstractItemView { background-color: #111316; color: #f5f5f5; }"
        "QLineEdit { background-color: #ffffff; color: #000000; border: 2px solid #f5d100;"
        "border-radius: 4px; padding: 6px; font-size: 18px; }"
        "QPushButton { background-color: #111316; color: #f5f5f5; border: 1px solid #2a2d31;"
        "border-radius: 5px; padding: 10px 18px; font-size: 14px; } QPushButton:hover { border-color: #1a9000; }"
        "QPushButton:disabled { color: #55585e; }");
    applyDarkTitleBar(this);
    resize(1100, 820);

    m_folder = QCoreApplication::applicationDirPath();
    m_table = TableDimensions::load(m_folder.toStdString());
    m_capture.setTableDimensions(m_table);
    m_capture.loadCalibrations(m_folder.toStdString());
    m_steps = steps(m_table);
    for (const Step& step : m_steps)
    {
        State state;
        state.matches.resize(step.targets.size());
        state.tape.resize(step.distances.size(), 0.0);
        m_states.push_back(state);
    }

    QVBoxLayout* root = new QVBoxLayout(this);
    m_choice = new QComboBox(this);
    m_choice->setMaxVisibleItems(30);
    for (size_t i = 0; i < m_steps.size(); ++i) m_choice->addItem(QString());
    root->addWidget(m_choice);

    m_instructions = new QLabel(this);
    m_instructions->setWordWrap(true);
    m_instructions->setStyleSheet("font-size: 19px;");
    root->addWidget(m_instructions);

    m_places = new QLabel(this);
    m_places->setWordWrap(true);
    m_places->setStyleSheet("color: #a0a4ab;");
    root->addWidget(m_places);

    m_view = new TuningTableView(this);
    root->addWidget(m_view, 1);

    m_report = new QLabel(this);
    m_report->setWordWrap(true);
    m_report->setStyleSheet("font-size: 16px;");
    root->addWidget(m_report);

    m_entries = new QWidget(this);
    m_entriesLayout = new QVBoxLayout(m_entries);
    m_entriesLayout->setContentsMargins(0, 0, 0, 0);
    root->addWidget(m_entries);

    QHBoxLayout* buttons = new QHBoxLayout();
    auto button = [&](const QString& text) {
        QPushButton* created = new QPushButton(text, this);
        created->setAutoDefault(false);
        buttons->addWidget(created);
        return created;
    };
    m_previous = button("< Precedent");
    m_check = button("Verifier (photo)");
    m_live = button("Ouvrir la table en direct...");
    m_clear = button("Recommencer");
    m_next = button("Suivant >");
    m_delay = new QCheckBox("Attendre 5 secondes avant la photo", this);
    m_delay->setChecked(true);
    buttons->addWidget(m_delay);
    buttons->addStretch();
    QPushButton* close = button("Fermer");
    root->addLayout(buttons);

    m_timer = new QTimer(this);
    m_timer->setInterval(1000);
    connect(m_timer, &QTimer::timeout, this, [this]() {
        if (--m_countdown > 0)
        {
            m_report->setText(QString("Ecartez-vous... photo dans %1").arg(m_countdown));
            return;
        }
        m_timer->stop();
        check();
    });

    connect(m_choice, &QComboBox::activated, this, &TuningDialog::showStep);
    connect(m_previous, &QPushButton::clicked, this, [this]() { showStep(m_index - 1); });
    connect(m_next, &QPushButton::clicked, this, [this]() { showStep(m_index + 1); });
    connect(m_check, &QPushButton::clicked, this, &TuningDialog::startCheck);
    connect(m_clear, &QPushButton::clicked, this, &TuningDialog::clearStep);
    connect(m_live, &QPushButton::clicked, this, [this]() {
        LiveTableDialog dialog(this);
        dialog.exec();
    });
    connect(close, &QPushButton::clicked, this, &QDialog::accept);

    // On reprend au premier exercice jamais reussi.
    updateTitles();
    int first = 0;
    const QSettings settings(m_folder + "/settings.ini", QSettings::IniFormat);
    while (first + 1 < static_cast<int>(m_steps.size())
           && settings.value(QString("reglage/etape_%1").arg(first + 1)).toString() == "bon")
    {
        ++first;
    }
    showStep(first);
}

void TuningDialog::done(int result)
{
    m_timer->stop();
    if (m_unsaved) record();
    QDialog::done(result);
}

std::vector<int> TuningDialog::camerasOf(const Step& step) const
{
    std::vector<int> cameras;
    if (step.targets.empty() || step.kind == Kind::Ghosts) return step.cameras;
    for (int camera = 0; camera < 3; ++camera)
    {
        const bool used = std::any_of(step.targets.begin(), step.targets.end(), [&](const Target& target) {
            return cameraFor(step, target, m_capture) == camera;
        });
        if (used) cameras.push_back(camera);
    }
    return cameras;
}

QString TuningDialog::placesOf(const Step& step) const
{
    if (step.targets.empty()) return QString();
    QStringList lines;
    if (step.kind == Kind::Seam)
    {
        lines << QString("Posez la blanche a 10 cm pres de la place du dessin "
                         "(environ %1 cm de la bande cote baulk).").arg(step.targets[0].x, 0, 'f', 0);
        return lines.join("\n");
    }
    QStringList spots;
    bool loose = false;
    for (const Target& target : step.targets)
    {
        if (target.onSpot) spots << ballName(target);
        else loose = true;
    }
    if (loose) lines << "Posez les billes a peu pres comme sur le dessin : leur place n'a pas a etre mesuree.";
    if (!spots.isEmpty()) lines << "Exactement sur leur point : " + spots.join(", ") + ".";
    if (!step.distances.empty())
    {
        lines << "Puis mesurez au metre, de centre a centre, les billes reliees par le trait jaune.";
    }
    return lines.join("\n");
}

void TuningDialog::updateTitles()
{
    const QSettings settings(m_folder + "/settings.ini", QSettings::IniFormat);
    for (size_t i = 0; i < m_steps.size(); ++i)
    {
        const QString status = settings.value(QString("reglage/etape_%1").arg(i + 1)).toString();
        m_choice->setItemText(static_cast<int>(i), QString("Exercice %1 sur %2 - %3%4")
            .arg(i + 1).arg(m_steps.size())
            .arg(QString::fromStdString(m_steps[i].title))
            .arg(status.isEmpty() ? QString() : "   [" + status + "]"));
    }
}

void TuningDialog::showStep(int index)
{
    if (index < 0 || index >= static_cast<int>(m_steps.size())) return;
    if (m_unsaved) record();
    m_timer->stop();
    m_message.clear();
    m_index = index;
    const Step& step = m_steps[index];
    State& state = m_states[index];

    m_choice->setCurrentIndex(index);
    QString cameras;
    for (const int camera : camerasOf(step)) cameras += QString(cameras.isEmpty() ? "%1" : ", %1").arg(camera + 1);
    m_instructions->setText(QString::fromStdString(step.instructions) + "   (camera " + cameras + ")");
    m_places->setText(placesOf(step));

    m_differences.clear();
    while (QLayoutItem* item = m_entriesLayout->takeAt(0))
    {
        delete item->widget();
        delete item;
    }
    // Une ligne de saisie : texte, case, resultat de la comparaison.
    auto addRow = [this](const QString& text, QWidget* box, QLabel* difference) {
        QWidget* row = new QWidget(m_entries);
        QHBoxLayout* layout = new QHBoxLayout(row);
        layout->setContentsMargins(0, 0, 0, 0);
        QLabel* label = new QLabel(text, row);
        label->setMinimumWidth(260);
        layout->addWidget(label);
        box->setParent(row);
        layout->addWidget(box);
        if (difference)
        {
            difference->setParent(row);
            layout->addWidget(difference, 1);
        }
        else
        {
            layout->addStretch();
        }
        m_entriesLayout->addWidget(row);
    };
    for (size_t i = 0; i < step.distances.size(); ++i)
    {
        const Distance& distance = step.distances[i];
        // Un champ de saisie vide : on clique et on tape, virgule ou point.
        QLineEdit* box = numberField("tapez ici, en cm", "\\d{0,3}([.,]\\d{0,2})?");
        if (state.tape[i] > 0.0) box->setText(QString::number(state.tape[i]).replace('.', ','));
        QLabel* difference = new QLabel();
        m_differences.push_back(difference);
        addRow(ballName(step.targets[distance.first]) + " - " + ballName(step.targets[distance.second])
                   + ", au metre (cm) :", box, difference);
        connect(box, &QLineEdit::textChanged, this, [this, i](const QString& text) {
            m_states[m_index].tape[i] = QString(text).replace(',', '.').toDouble();
            m_unsaved = true;
            refresh();
        });
    }
    if (step.kind == Kind::Potting)
    {
        auto addCount = [&](const QString& text, int State::*field) {
            QLineEdit* box = numberField("tapez le nombre", "1[0-5]|[0-9]");
            if (state.*field >= 0) box->setText(QString::number(state.*field));
            addRow(text, box, nullptr);
            connect(box, &QLineEdit::textChanged, this, [this, field](const QString& text) {
                m_states[m_index].*field = text.isEmpty() ? -1 : text.toInt();
                m_unsaved = true;
                refresh();
            });
        };
        addCount("Rouges vraiment empochees :", &State::potted);
        addCount("Rouges comptees a l'ecran :", &State::counted);
    }

    m_previous->setEnabled(index > 0);
    m_next->setEnabled(index + 1 < static_cast<int>(m_steps.size()));
    m_check->setVisible(step.kind != Kind::Potting);
    m_delay->setVisible(step.kind != Kind::Potting);
    m_live->setVisible(step.kind == Kind::Potting);
    refresh();
}

QString TuningDialog::statusOf(int index) const
{
    const Step& step = m_steps[index];
    const State& state = m_states[index];
    if (step.kind == Kind::Potting)
    {
        if (state.potted < 0 || state.counted < 0) return QString();
        return state.potted == state.counted ? "bon" : "a revoir";
    }
    if (!state.checked) return QString();

    bool good = true;
    size_t extras = 0;
    for (const auto& list : state.extras) extras += list.size();
    if (step.kind == Kind::Ghosts) return extras == 0 ? "bon" : "a revoir";

    for (size_t i = 0; i < step.targets.size(); ++i)
    {
        const auto& match = state.matches[i];
        if (!match) return QString();
        good = good && match->seen && match->found.color == step.targets[i].color;
    }
    if (step.kind == Kind::Seam)
    {
        good = good && gap(state.matches[0]->found, state.matches[1]->found) <= kGoodDistanceCm;
    }
    else
    {
        good = good && extras == 0;
    }
    if (step.kind == Kind::Count) good = good && state.reds == step.reds;
    for (size_t i = 0; good && i < step.distances.size(); ++i)
    {
        const auto& a = state.matches[step.distances[i].first];
        const auto& b = state.matches[step.distances[i].second];
        if (state.tape[i] <= 0.0) return QString();
        good = std::abs(gap(a->found, b->found) - state.tape[i]) <= kGoodDistanceCm;
    }
    return good ? "bon" : "a revoir";
}

QString TuningDialog::reportOf(int index) const
{
    const Step& step = m_steps[index];
    const State& state = m_states[index];
    if (!state.checked) return QString();

    QStringList lines;
    QStringList problems;
    QStringList waiting;
    int seen = 0;
    double farthest = 0.0;
    for (size_t i = 0; i < step.targets.size(); ++i)
    {
        const Target& target = step.targets[i];
        const auto& match = state.matches[i];
        if (!match)
        {
            const QString camera = QString("camera %1").arg(cameraFor(step, target, m_capture) + 1);
            if (!waiting.contains(camera)) waiting << camera;
        }
        else if (step.kind == Kind::Ghosts)
        {
            continue;
        }
        else if (!match->seen)
        {
            problems << ballName(target) + " non vue";
        }
        else if (match->found.color != target.color)
        {
            problems << ballName(target) + " vue comme " + QString::fromStdString(match->found.color);
        }
        else
        {
            ++seen;
            if (target.onSpot) farthest = std::max(farthest, match->errorCm);
        }
    }
    for (int camera = 0; camera < 3; ++camera)
    {
        for (const Found& extra : state.extras[camera])
        {
            problems << QString("bille en trop (%1), marquee ? sur le dessin")
                            .arg(QString::fromStdString(extra.color));
        }
    }

    if (step.kind == Kind::Ghosts)
    {
        lines << (problems.isEmpty() ? QString("Aucune bille inventee : bon.") : problems.join(", "));
    }
    else
    {
        lines << QString("%1 bille(s) reconnue(s) sur %2.").arg(seen).arg(step.targets.size());
        if (!problems.isEmpty()) lines << "A revoir : " + problems.join(", ");
        if (farthest > 0.0)
        {
            lines << QString("Billes sur leur point : ecart le plus grand %1 cm (pose a la main comprise).")
                         .arg(farthest, 0, 'f', 1);
        }
        for (size_t i = 0; i < step.distances.size(); ++i)
        {
            if (state.tape[i] <= 0.0)
            {
                lines << "Mesurez au metre et tapez votre mesure ci-dessous.";
                break;
            }
        }
    }
    if (step.kind == Kind::Count && state.reds >= 0)
    {
        lines << QString("Rouges comptees dans le paquet : %1 sur %2.").arg(state.reds).arg(step.reds);
    }
    if (step.kind == Kind::Seam && state.matches[0] && state.matches[1]
        && state.matches[0]->seen && state.matches[1]->seen)
    {
        const double difference = gap(state.matches[0]->found, state.matches[1]->found);
        lines << QString("Ecart entre les 2 cameras : %1 mm, %2.").arg(difference * 10.0, 0, 'f', 0)
                     .arg(difference <= kGoodDistanceCm ? "bon" : "A CORRIGER");
    }
    if (!waiting.isEmpty()) lines << "Il reste a verifier : " + waiting.join(", ") + ".";
    return lines.join("\n");
}

void TuningDialog::refresh()
{
    const Step& step = m_steps[m_index];
    const State& state = m_states[m_index];

    std::vector<Found> extras;
    for (const auto& list : state.extras) extras.insert(extras.end(), list.begin(), list.end());
    m_view->show(m_table, step.targets, state.matches, extras, step.kind == Kind::Ghosts, step.distances);

    QString text = reportOf(m_index);
    if (!m_message.isEmpty()) text = text.isEmpty() ? m_message : m_message + "\n" + text;
    if (text.isEmpty())
    {
        text = step.kind == Kind::Potting
            ? QString("Notez les deux nombres quand vous avez fini.")
            : QString("Posez les billes, puis cliquez \"Verifier (photo)\".");
    }
    m_report->setText(text);

    for (size_t i = 0; i < m_differences.size(); ++i)
    {
        const auto& a = state.matches[step.distances[i].first];
        const auto& b = state.matches[step.distances[i].second];
        QString line = "logiciel : apres la photo";
        if (a && b && a->seen && b->seen)
        {
            const double measured = gap(a->found, b->found);
            line = QString("logiciel : %1 cm").arg(measured, 0, 'f', 1);
            if (state.tape[i] > 0.0)
            {
                line += QString("   difference %1 mm, %2").arg(std::abs(measured - state.tape[i]) * 10.0, 0, 'f', 0)
                            .arg(std::abs(measured - state.tape[i]) <= kGoodDistanceCm ? "bon" : "A CORRIGER");
            }
        }
        m_differences[i]->setText(line);
    }

    const QString status = statusOf(m_index);
    if (!status.isEmpty())
    {
        QSettings settings(m_folder + "/settings.ini", QSettings::IniFormat);
        settings.setValue(QString("reglage/etape_%1").arg(m_index + 1), status);
        settings.sync();
        updateTitles();
    }
}

void TuningDialog::clearStep()
{
    State state;
    state.matches.resize(m_steps[m_index].targets.size());
    state.tape.resize(m_steps[m_index].distances.size(), 0.0);
    m_states[m_index] = state;
    m_unsaved = false;
    QSettings(m_folder + "/settings.ini", QSettings::IniFormat).remove(QString("reglage/etape_%1").arg(m_index + 1));
    updateTitles();
    showStep(m_index);
}

void TuningDialog::startCheck()
{
    for (QPushButton* button : { m_previous, m_check, m_clear, m_next }) button->setEnabled(false);
    m_choice->setEnabled(false);
    if (!m_delay->isChecked())
    {
        check();
        return;
    }
    m_countdown = kCountdownSeconds;
    m_report->setText(QString("Ecartez-vous... photo dans %1").arg(m_countdown));
    m_timer->start();
}

void TuningDialog::check()
{
    const Step& step = m_steps[m_index];
    State& state = m_states[m_index];
    const CameraSetup::Placements placements = CameraSetup::placements();
    const std::vector<int> uncalibrated = m_capture.uncalibratedCameras();
    const std::array<double, 4> limits = m_capture.zoneLimitsCm();
    const std::vector<int> cameras = camerasOf(step);
    QDir().mkpath(m_folder + "/reglage");

    QStringList problems;
    m_report->setText("Photo en cours, ne bougez pas les billes...");
    QGuiApplication::setOverrideCursor(Qt::WaitCursor);
    QCoreApplication::processEvents(QEventLoop::ExcludeUserInputEvents);
    for (const int camera : cameras)
    {
        const QString name = QString("camera %1").arg(camera + 1);
        if (std::find(uncalibrated.begin(), uncalibrated.end(), camera + 1) != uncalibrated.end())
        {
            problems << name + " pas encore calibree";
            continue;
        }
        if (!placements[camera].present)
        {
            problems << name + " non branchee";
            continue;
        }
        cv::Mat photo;
        {
            cv::VideoCapture video(placements[camera].openCvIndex);
            if (video.isOpened())
            {
                video.set(cv::CAP_PROP_FOURCC, cv::VideoWriter::fourcc('M', 'J', 'P', 'G'));
                video.set(cv::CAP_PROP_FRAME_WIDTH, 3840);
                video.set(cv::CAP_PROP_FRAME_HEIGHT, 2160);
                // Les premieres images sont mal exposees.
                for (int i = 0; i < 20; ++i) video.read(photo);
            }
        }
        if (photo.empty() || std::abs(static_cast<double>(photo.cols) / photo.rows - 16.0 / 9.0) > 0.02)
        {
            problems << name + " sans image";
            continue;
        }
        cv::imwrite((m_folder + QString("/reglage/etape%1_camera%2.jpg").arg(m_index + 1, 2, 10, QChar('0'))
                         .arg(camera + 1)).toStdString(), photo);

        const std::vector<Found> found = detect(m_capture, m_table, photo, camera);

        std::vector<Target> targets;
        std::vector<size_t> places;
        for (size_t i = 0; i < step.targets.size(); ++i)
        {
            if (cameraFor(step, step.targets[i], m_capture) == camera)
            {
                targets.push_back(step.targets[i]);
                places.push_back(i);
            }
        }
        const Evaluation evaluation = evaluate(targets, found);
        for (size_t i = 0; i < places.size(); ++i) state.matches[places[i]] = evaluation.matches[i];

        state.extras[camera].clear();
        if (step.kind == Kind::Count)
        {
            state.reds = static_cast<int>(std::count_if(found.begin(), found.end(),
                [](const Found& ball) { return ball.color == "Rouge"; }));
        }
        for (const Found& extra : evaluation.extras)
        {
            // La camera voit aussi chez ses voisines : ces billes-la ne comptent pas.
            const bool elsewhere = cameras.size() > 1 && step.kind != Kind::Seam
                && (extra.x < limits[camera] || extra.x > limits[camera + 1]);
            const bool rack = step.kind == Kind::Count && extra.color == "Rouge";
            if (!elsewhere && !rack && step.kind != Kind::Seam) state.extras[camera].push_back(extra);
        }
        state.checked = true;
    }
    QGuiApplication::restoreOverrideCursor();

    m_message = problems.isEmpty() ? QString()
        : "Pas verifie : " + problems.join(", ") + ". Une camera se rebranche toujours a sa place. "
          "Si le Mac demande l'autorisation, cliquez \"Autoriser\" puis recommencez.";
    for (QPushButton* button : { m_check, m_clear }) button->setEnabled(true);
    m_previous->setEnabled(m_index > 0);
    m_next->setEnabled(m_index + 1 < static_cast<int>(m_steps.size()));
    m_choice->setEnabled(true);
    refresh();
    if (state.checked) record();
}

void TuningDialog::record()
{
    m_unsaved = false;
    const Step& step = m_steps[m_index];
    const State& state = m_states[m_index];
    QDir().mkpath(m_folder + "/reglage");
    QFile file(m_folder + "/reglage/resultats.txt");
    if (!file.open(QIODevice::Append | QIODevice::Text)) return;

    QTextStream out(&file);
    out << "\n=== " << QDateTime::currentDateTime().toString("dd/MM/yyyy HH:mm:ss")
        << " - exercice " << m_index + 1 << " : " << QString::fromStdString(step.title)
        << " [" << statusOf(m_index) << "]\n";
    for (size_t i = 0; i < step.targets.size(); ++i)
    {
        const Target& target = step.targets[i];
        out << "  " << ballName(target) << " demandee " << target.x << " / " << target.y << " : ";
        const auto& match = state.matches[i];
        if (!match) out << "pas verifiee\n";
        else if (!match->seen) out << "non vue\n";
        else out << "vue " << QString::fromStdString(match->found.color) << " a "
                 << QString::number(match->found.x, 'f', 1) << " / " << QString::number(match->found.y, 'f', 1) << "\n";
    }
    for (size_t i = 0; i < step.distances.size(); ++i)
    {
        const auto& a = state.matches[step.distances[i].first];
        const auto& b = state.matches[step.distances[i].second];
        out << "  distance " << i + 1 << " : au metre " << state.tape[i] << " cm, logiciel ";
        if (a && b && a->seen && b->seen) out << QString::number(gap(a->found, b->found), 'f', 1) << " cm\n";
        else out << "-\n";
    }
    if (step.kind == Kind::Potting) out << "  empochees " << state.potted << ", comptees " << state.counted << "\n";
    out << reportOf(m_index) << "\n";
}
