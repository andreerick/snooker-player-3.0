#include "GuideDialog.h"
#include "UiUtils.h"

#include <QComboBox>
#include <QDialog>
#include <QDir>
#include <QHBoxLayout>
#include <QLabel>
#include <QPixmap>
#include <QPushButton>
#include <QResizeEvent>
#include <QShortcut>
#include <QSignalBlocker>
#include <QVBoxLayout>

#include <algorithm>
#include <iterator>

namespace
{
    // Les etapes de la liste, avec la diapo ou chacune commence.
    struct Step { int slide; const char* name; };
    constexpr Step kSteps[] = {
        { Guide::kSommaire, "Les etapes, dans l'ordre" },
        { 3, "1. Mesurer le billard" },
        { Guide::kQrCodes, "2. La carte QR code" },
        { 5, "3. Poser les 10 cartes" },
        { 6, "La place de chaque carte" },
        { 7, "4. Installer les cameras" },
        { 8, "5. Brancher les cameras" },
        { Guide::kMire, "6. Regler dans la Mire" },
        { Guide::kCalibrage, "7. Calibrer" },
        { 11, "8. Verifier l'alignement" },
        { 12, "9. Les exercices de reglage" },
    };

    class GuideDialog : public QDialog
    {
    public:
        explicit GuideDialog(QWidget* parent) : QDialog(parent)
        {
            setObjectName("guide");
            setWindowTitle("Guide");
            setAttribute(Qt::WA_DeleteOnClose);
            setStyleSheet(
                "QDialog { background-color: #000000; } QLabel { color: #f5f5f5; font-size: 13px; }"
                "QComboBox { background-color: #111316; color: #f5f5f5; border: 1px solid #2a2d31;"
                "border-radius: 5px; padding: 6px 10px; }"
                "QComboBox QAbstractItemView { background-color: #111316; color: #f5f5f5; }"
                "QPushButton { background-color: #111316; color: #f5f5f5; border: 1px solid #2a2d31;"
                "border-radius: 5px; padding: 8px 16px; } QPushButton:hover { border-color: #1a9000; }"
                "QPushButton:disabled { color: #55585e; }");
            applyDarkTitleBar(this);

            const QDir folder(GUIDE_DIR_PATH);
            for (const QString& name : folder.entryList({ "diapo_*.jpg" }, QDir::Files, QDir::Name))
                m_files << folder.filePath(name);

            QVBoxLayout* root = new QVBoxLayout(this);
            m_steps = new QComboBox(this);
            m_steps->setFocusPolicy(Qt::NoFocus);
            m_steps->setMaxVisibleItems(int(std::size(kSteps)));
            for (const Step& step : kSteps) m_steps->addItem(step.name);
            connect(m_steps, &QComboBox::activated, this, [this](int i) { show(kSteps[i].slide - 1); });
            root->addWidget(m_steps);

            m_slide = new QLabel(this);
            m_slide->setAlignment(Qt::AlignCenter);
            m_slide->setMinimumSize(640, 360);
            m_slide->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Ignored);
            root->addWidget(m_slide, 1);

            QHBoxLayout* row = new QHBoxLayout();
            m_previous = button("< Precedent", row);
            m_next = button("Suivant >", row);
            // Grands boutons : on les vise depuis la table, loin de l'ecran.
            for (QPushButton* b : { m_previous, m_next })
            {
                b->setStyleSheet("font-size: 22px; font-weight: bold; padding: 10px 24px;");
                b->setMinimumSize(220, 64);
            }
            m_position = new QLabel(this);
            row->addWidget(m_position);
            row->addStretch(1);
            QPushButton* close = button("Fermer", row);
            root->addLayout(row);

            connect(m_previous, &QPushButton::clicked, this, [this]() { show(m_index - 1); });
            connect(m_next, &QPushButton::clicked, this, [this]() { show(m_index + 1); });
            connect(close, &QPushButton::clicked, this, &QDialog::close);
            connect(new QShortcut(QKeySequence(Qt::Key_Left), this), &QShortcut::activated,
                    this, [this]() { show(m_index - 1); });
            connect(new QShortcut(QKeySequence(Qt::Key_Right), this), &QShortcut::activated,
                    this, [this]() { show(m_index + 1); });
            resize(960, 600);
        }

        // Affiche la diapo demandee (la premiere porte le numero 0 ici).
        void show(int index)
        {
            if (m_files.isEmpty())
            {
                m_slide->setText("Les diapos du guide sont introuvables.");
                m_previous->setEnabled(false);
                m_next->setEnabled(false);
                return;
            }
            m_index = std::clamp(index, 0, int(m_files.size()) - 1);
            m_image = QPixmap(m_files[m_index]);
            m_previous->setEnabled(m_index > 0);
            m_next->setEnabled(m_index + 1 < m_files.size());
            m_position->setText(QString("Diapo %1 sur %2").arg(m_index + 1).arg(m_files.size()));
            // La liste suit les boutons Suivant et Precedent.
            int current = 0;
            for (int i = 0; i < int(std::size(kSteps)); ++i)
                if (kSteps[i].slide <= m_index + 1) current = i;
            const QSignalBlocker blocker(m_steps);
            m_steps->setCurrentIndex(current);
            draw();
        }

    protected:
        void resizeEvent(QResizeEvent* event) override
        {
            QDialog::resizeEvent(event);
            draw();
        }

    private:
        QPushButton* button(const QString& text, QHBoxLayout* row)
        {
            QPushButton* b = new QPushButton(text, this);
            b->setAutoDefault(false);
            b->setFocusPolicy(Qt::NoFocus);
            row->addWidget(b);
            return b;
        }

        void draw()
        {
            if (m_image.isNull()) return;
            const qreal ratio = devicePixelRatioF();
            QPixmap scaled = m_image.scaled(m_slide->size() * ratio, Qt::KeepAspectRatio,
                                            Qt::SmoothTransformation);
            scaled.setDevicePixelRatio(ratio);
            m_slide->setPixmap(scaled);
        }

        QStringList m_files;
        QPixmap m_image;
        int m_index = 0;
        QComboBox* m_steps = nullptr;
        QLabel* m_slide = nullptr;
        QLabel* m_position = nullptr;
        QPushButton* m_previous = nullptr;
        QPushButton* m_next = nullptr;
    };
}

void Guide::open(QWidget* parent, int slide)
{
    // Une seule fenetre par ecran : on la reutilise si elle est deja ouverte.
    auto* dialog = static_cast<GuideDialog*>(parent->findChild<QDialog*>("guide", Qt::FindDirectChildrenOnly));
    if (!dialog) dialog = new GuideDialog(parent);
    dialog->show(slide - 1);
    dialog->QWidget::show();
    dialog->raise();
    dialog->activateWindow();
}
