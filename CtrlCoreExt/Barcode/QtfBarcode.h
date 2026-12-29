#pragma once

#include <CtrlCoreExt/Barcode/Barcode.h>
#include <RichText/RichText.h>

namespace Upp {

template <>
inline String AsString<lz::Barcode>(const lz::Barcode& barcode)
{
	DrawingDraw d(barcode.GetSize() * 600 / 72);
	d.DrawDrawing(d.GetSize(), barcode.AsDrawing());
	return AsQTF(CreateDrawingObject(d.GetResult(), d.GetSize(), d.GetSize()));
}

template <>
inline String AsString<lz::Code128>(const lz::Code128& barcode)
{
	return AsString<lz::Barcode>(barcode);
}

template <>
inline String AsString<lz::EAN>(const lz::EAN& barcode)
{
	return AsString<lz::Barcode>(barcode);
}

template <>
inline String AsString<lz::ITF>(const lz::ITF& barcode)
{
	return AsString<lz::Barcode>(barcode);
}

template <>
inline String AsString<lz::PDF417>(const lz::PDF417& barcode)
{
	return AsString<lz::Barcode>(barcode);
}

} // namespace Upp
