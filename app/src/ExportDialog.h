/**
 * 내보내기 대화상자입니다.
 *
 * 형식, 품질, 샘플레이트, 범위, 스템과 MIDI, 저장할 곳을 설정합니다.
 * 내보내는 동안 진행 막대를 표시하고 끝나면 길이와 음량을 표시합니다.
 */
#pragma once

#include "Exporter.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>
#include <memory>
#include <optional>

namespace daw
{

class ExportDialog final : public juce::Component, private juce::Timer
{
public:
    struct Song
    {
        /**
         * 현재 문서
         *
         * 저장하지 않은 편집도 포함합니다.
         */
        mr::Composition composition;

        /**
         * 곡 파일
         *
         * 기본 파일 이름에 사용합니다.
         */
        juce::File projectFile;

        /**
         * 선택한 음표가 걸친 마디
         *
         * 마디 범위의 처음 값으로 사용합니다.
         */
        std::optional<std::pair<int, int>> selectedBars;
    };

    ExportDialog (Song song, ExportSettings defaults, juce::File directory);
    ~ExportDialog() override;

    /**
     * 내보내기를 시작할 때 호출하는 함수
     *
     * 앱 설정에 선택한 값을 저장합니다.
     */
    std::function<void (const ExportSettings&)> onStart;
    std::function<void (const ExportResult&)> onFinished;

    ExportSettings settings() const;
    void setSettings (const ExportSettings& settings);
    void startExport (bool askBeforeOverwrite = true);
    void stopExport();
    bool busy() const noexcept { return job_ != nullptr && ! result_.has_value(); }
    const std::optional<ExportResult>& result() const noexcept { return result_; }

    /**
     * 지난 내보내기가 악기를 메시지 스레드에서 생성했는지 반환합니다.
     */
    bool lastBuiltOnMessageThread() const noexcept { return builtOnMessageThread_; }
    static int songLastBar (const mr::Composition& composition);

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void fillQualities (const ExportSettings& wanted);
    void updateFile();
    void updateState();
    void finished (const ExportResult& result);
    void chooseFile();
    juce::String rangeSuffix() const;

    Song song_;
    juce::File directory_;
    juce::String baseName_;
    bool customName_ = false;

    /**
     * 파일 선택 창에서 덮어쓰기를 이미 확인한 파일
     */
    juce::File confirmed_;
    int lastBar_ = 1;

    juce::ComboBox format_, quality_, sampleRate_, range_;
    juce::TextEditor firstBar_, lastBarField_;
    juce::ToggleButton stems_, midi_, videoSound_;

    /**
     * 곡의 영상 파일
     *
     * 영상이 없으면 영상 형식을 선택할 수 없습니다.
     */
    juce::File video_;
    juce::Label file_, status_;
    juce::TextButton change_, start_, close_, reveal_;
    double progressValue_ = 0.0;
    juce::ProgressBar progress_ { progressValue_ };
    std::unique_ptr<ExportJob> job_;
    std::optional<ExportResult> result_;
    std::unique_ptr<juce::FileChooser> chooser_;
    bool updating_ = false;
    bool builtOnMessageThread_ = false;
};

} // namespace daw
