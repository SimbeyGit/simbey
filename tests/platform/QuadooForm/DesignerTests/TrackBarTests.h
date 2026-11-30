static HRESULT DesignerTrackBars()
{
	HRESULT hr;
	HWND host = Host();
	TStackRef<QFD::CDesignerEditor> editor;
	TStackRef<IQuadooControlContainer> root;
	TStackRef<IQuadooControl> control;
	TStackRef<IQuadooWinControl> native;
	TStackRef<IJSONObject> saved;
	TStackRef<IJSONObject> again;
	TStackRef<IJSONValue> value;
	GUID id;
	UINT index;
	DWORD flags;
	HWND window;
	QuadooForm::Rect bounds = {10,10,150,45};
	CheckIf(!host,E_FAIL);
	Check(CreateEditor(host,&editor));
	for(UINT form = 0; form < 2; form++)
	{
		QFD::CSelectionProperties properties;
		Check(editor->NewDocument(form != 0));
		HWND tools = GetDlgItem(editor->Window(),102);
		INT row = FindTool(tools,L"TrackBar");
		REQUIRE(row > 0 && PaletteRowImage(tools,row) >= 4);
		root.Release();
		control.Release();
		native.Release();
		saved.Release();
		again.Release();
		Check(editor->Document().Root()->QueryInterface(&root));
		Check(editor->AddControl(RSTRING_CAST(L"TrackBar"),root,&bounds,&id));
		Check(editor->Document().Find(id,&control));
		REQUIRE(InspectorRow(editor,L"Position") >= 0 && InspectorRow(editor,L"Orientation") >= 0 && InspectorRow(editor,L"Frequency") >= 0);
		Check(properties.Initialize(&editor->Document(),&id,1));
		Check(properties.Find(RSTRING_CAST(L"Position"),&index,&flags));
		value.Release();
		Check(JSONCreateInteger(7,&value));
		Check(editor->SetSelectedProperty(index,value));
		Check(control->QueryInterface(&native));
		Check(native->GetHandle(&window));
		REQUIRE(SendMessageW(window,TBM_GETPOS,0,0) == 7);
		Check(properties.Find(RSTRING_CAST(L"Orientation"),&index,&flags));
		value.Release();
		Check(JSONCreateInteger(1,&value));
		Check(editor->SetSelectedProperty(index,value));
		Check(native->GetHandle(&window));
		REQUIRE(GetWindowLongW(window,GWL_STYLE) & TBS_VERT);
		Check(editor->Document().Serialize(&saved));
		Check(editor->LoadDefinition(saved));
		Check(editor->Document().Serialize(&again));
		REQUIRE(!JSONCompareObjects(saved,again));
		control.Release();
		native.Release();
		Check(editor->Document().Find(id,&control));
		REQUIRE(QFD::IntProperty(control,L"Position") == 7);
	}
	hr = S_OK;
Cleanup:
	editor.Release();
	if(host)
	{
		DestroyWindow(host);
	}
	return hr;
}
