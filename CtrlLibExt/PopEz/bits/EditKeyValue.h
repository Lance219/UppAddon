#pragma once

BEGIN_NAMESPACE_LZ

class EditKeyValue : public EditField, public Upp::Convert {
public:
	EditKeyValue()
	{
		EditField::SetConvert(*this);
	}

	Value Format(const Value& key) const override;
	Value Scan(const Value& text) const override;
	void  SetData(const Value& value) override;
	Value GetData() const override;
	void  Updated() override;
	void  LeftDouble(Point, dword) override { WhenLeftDouble(); }

	void SetKeyValue(const Value& key, const Value& value);

	EditKeyValue& SetConvert(const Convert& conv)
	{
		chained = &conv;
		return *this;
	}

private:
	Value          key;
	const Convert* chained = nullptr;
	bool           matched = false;

	bool IsMatched() const { return matched; }
	void SetMatched(bool v) { matched = v; }

public:
	Upp::Event<> WhenLeftDouble;
};

END_NAMESPACE
