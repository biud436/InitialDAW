/**
 * 쪽마다 회색조 그림 하나를 담는 PDF를 생성합니다.
 *
 * 악보의 PDF 내보내기와 인쇄가 사용합니다.
 * 그림은 무손실 Flate 압축이고 쪽 크기는 포인트 단위입니다.
 */
#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace mr
{

struct PdfPage
{
    int pixelWidth = 0, pixelHeight = 0;

    /**
     * 회색조 픽셀
     *
     * 위에서 아래로 한 픽셀에 8비트를 사용합니다. 0은 검정이고 255는 흰색입니다.
     */
    std::vector<uint8_t> gray;

    /**
     * 쪽 크기(포인트)
     *
     * 기본값은 A4입니다.
     */
    double widthPoints = 595.28, heightPoints = 841.89;
};

struct PdfInfo
{
    std::string title, subject;                      // UTF-8
    std::string creator = "InitialDAW";
};

std::vector<uint8_t> imagePdf (const std::vector<PdfPage>& pages, const PdfInfo& info = {});
bool writeImagePdf (const std::vector<PdfPage>& pages, const PdfInfo& info, const std::string& path, std::string* error = nullptr);

} // namespace mr
