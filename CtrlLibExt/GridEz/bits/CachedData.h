// Included inside class GridEz (per-instance layout cache).
struct CachedData {
	CAManager      map;
	Size           orig_size{0, 0};
	int            orig_position = 0;
	int            resizing_rc = -1;
	unsigned short orig_dimension = 0;
	bool           is_row = false;
	Vector<short>  orig_dimensions;

	bool scrollx_changed         = true;
	bool scrolly_changed         = true;
	bool x_dimension_recalculate = true;
	bool y_dimension_recalculate = true;
	bool joined_cell_changed     = true;

	void FlagMarkAll()
	{
		scrollx_changed = scrolly_changed = true;
		x_dimension_recalculate = y_dimension_recalculate = true;
		joined_cell_changed = true;
	}

	void FlagClearAll()
	{
		scrollx_changed = scrolly_changed = false;
		x_dimension_recalculate = y_dimension_recalculate = false;
		joined_cell_changed = false;
	}

	bool IsAnyFlagSet() const
	{
		return scrollx_changed || scrolly_changed || x_dimension_recalculate ||
		       y_dimension_recalculate || joined_cell_changed;
	}

	bool NoFlagIsSet() const { return !IsAnyFlagSet(); }
};
