static HRESULT LoadComponentAdapterScript(IQuadooObject* control, PCWSTR text, UINT length, IQuadooVM** result)
{
	HRESULT hr;
	TStackRef<IQuadooInstanceLoader> loader;
	TStackRef<IQuadooVM> vm;
	TStackRef<IQuadooObject> exception;
	CMemoryStream code;
	CCompilerStatus compiler;
	HRESULT registered;
	Check(QuadooParseTextToStream(SLP(L"ComponentAdapterTests.quadoo"),text,length,0,&code,NULL,&compiler));
	Check(QVMCreateLoader(NULL,&loader));
	Check(loader->AddInstance(RSTRING_CAST(L"ComponentAdapterTests"),NULL,&code,code.DataRemaining(),NULL));
	Check(loader->LoadVM(RSTRING_CAST(L"ComponentAdapterTests"),&registered,&vm));
	Check(vm->AddGlobal(RSTRING_CAST(L"Control"),control));
	Check(vm->RunConstructor(&exception));
	REQUIRE(!exception);
	*result = vm.Detach();
Cleanup:
	return hr;
}

static HRESULT StatusPanelsAdapterTests()
{
	HRESULT hr;
	TStackRef<IJSONObject> definition;
	TStackRef<IQuadooForm> form;
	TStackRef<IQuadooControl> control;
	TStackRef<AQVM::CComponentObject> wrapper;
	TStackRef<IQuadooVM> vm;
	QuadooVM::QVARIANT collection = {QuadooVM::Null};
	QuadooVM::QVARIANT panel = {QuadooVM::Null};
	QuadooVM::QVARIANT result = {QuadooVM::Null};
	QuadooVM::QVARIANT index = {QuadooVM::I4};
	static const WCHAR script[] =
		L"function PanelChecks()\n{\n"
		L"\tvar panels = Control.Panels;\n\tvar first = Control.Panels[0];\n"
		L"\tif(first.Text != \"Ready\" || panels[0].Width != 120) return false;\n"
		L"\tControl.Panels[0].Text = \"Updated\";\n\tControl.Panels[0].Width = 176;\n\tControl.Panels[0].Icon = 3;\n"
		L"\tif(first.Text != \"Updated\" || first.Width != 176 || first.Icon != 3) return false;\n"
		L"\tvar second = panels.Add();\n\tsecond.Text = \"Second\";\n\tpanels.Move(first,1);\n"
		L"\tif(Control.Panels[0].Text != \"Second\" || first.Index != 1) return false;\n"
		L"\tvar inserted = panels.Insert(0);\n\tinserted.Text = \"Inserted\";\n"
		L"\tif(Control.Panels[0].Text != \"Inserted\" || first.Index != 2) return false;\n"
		L"\tpanels.Delete(inserted);\n\tpanels.Delete(0);\n\tControl.SizeGrip = false;\n"
		L"\tif(Control.Panels.Count != 1 || Control.Panels[0].Text != \"Updated\") return false;\n"
		L"\tvar rejected = 0;\n\ttry { var badNegative = Control.Panels[-1]; } catch(error) { rejected++; }\n"
		L"\ttry { var badMissing = Control.Panels[1]; } catch(error) { rejected++; }\n"
		L"\ttry { var badType = Control.Panels[\"bad\"]; } catch(error) { rejected++; }\n"
		L"\treturn rejected == 3 && Control.Panels[0].Width == 176;\n}\n";
	Check(AQVM::ParseObject(SLP(L"{\"type\":\"Form\",\"name\":\"PanelsTest\",\"children\":[{\"type\":\"StatusBar\",\"name\":\"Status\",\"properties\":{\"Panels\":[{\"Text\":\"Ready\",\"Width\":120,\"Icon\":-1}]}}]}"),&definition));
	Check(QuadooCreateForm(NULL,NULL,definition,&form));
	Check(form->FindControl(RSTRING_CAST(L"Status"),&control));
	Check(AQVM::NewComponentObject(NULL,control,&wrapper));
	index.lVal = 0;
	Check(wrapper->GetIndexedProperty(NULL,RSTRING_CAST(L"Panels"),&index,&panel));
	REQUIRE(panel.eType == QuadooVM::Object);
	Check(wrapper->GetProperty(NULL,RSTRING_CAST(L"Panels"),&collection));
	Check(LoadComponentAdapterScript(wrapper,SLP(script),&vm));
	Check(Call(vm,L"PanelChecks",&result));
	REQUIRE(result.eType == QuadooVM::Bool && result.fVal);
	QVMClearVariant(&result);
	Check(panel.pObject->GetProperty(NULL,RSTRING_CAST(L"Width"),&result));
	REQUIRE(result.eType == QuadooVM::I4 && result.lVal == 176);
	QVMClearVariant(&result);
	Check(form->Destroy());
	REQUIRE(wrapper->GetIndexedProperty(NULL,RSTRING_CAST(L"Panels"),&index,&result) == QuadooForm::EDestroyed);
	REQUIRE(collection.pObject->GetIndexedProperty(NULL,NULL,&index,&result) == QuadooForm::EDestroyed);
	REQUIRE(panel.pObject->GetProperty(NULL,RSTRING_CAST(L"Text"),&result) == QuadooForm::EDestroyed);
	hr = S_OK;
Cleanup:
	QVMClearVariant(&collection);
	QVMClearVariant(&panel);
	QVMClearVariant(&result);
	if(vm)
	{
		vm->Unload();
	}
	if(form)
	{
		form->Destroy();
	}
	return hr;
}

static HRESULT TrackBarScriptTests()
{
	HRESULT hr;
	TStackRef<IJSONObject> definition;
	TStackRef<IQuadooForm> form;
	TStackRef<IQuadooControl> control;
	TStackRef<IQuadooWinControl> native;
	TStackRef<AQVM::CComponentObject> wrapper;
	TStackRef<IQuadooVM> vm;
	QuadooVM::QVARIANT result = {QuadooVM::Null};
	HWND window;
	static const WCHAR script[] =
		L"function TrackChecks()\n{\n"
		L"\tControl.Frequency = 5000;\n\tControl.Min = -100000;\n\tControl.Max = 250000;\n"
		L"\tControl.Position = 175000;\n\tControl.LineSize = 3;\n\tControl.PageSize = 20;\n"
		L"\tControl.Orientation = \"Vertical\";\n\tControl.TickMarks = \"Both\";\n"
		L"\tControl.TickStyle = \"None\";\n\tControl.Position = 500000;\n"
		L"\tif(Control.Position != 250000 || Control.LineSize != 3 || Control.PageSize != 20) return false;\n"
		L"\tControl.Max = 150000;\n\tif(Control.Position != 150000) return false;\n"
		L"\tvar rejected = false;\n\ttry { Control.Min = 150001; } catch(error) { rejected = true; }\n"
		L"\treturn rejected && Control.Min == -100000 && Control.Max == 150000;\n}\n";
	Check(AQVM::ParseObject(SLP(L"{\"type\":\"Form\",\"name\":\"TrackScripts\",\"children\":[{\"type\":\"TrackBar\",\"name\":\"Track\"}]}"),&definition));
	Check(QuadooCreateForm(NULL,NULL,definition,&form));
	Check(form->FindControl(RSTRING_CAST(L"Track"),&control));
	Check(AQVM::NewComponentObject(NULL,control,&wrapper));
	Check(LoadComponentAdapterScript(wrapper,SLP(script),&vm));
	Check(Call(vm,L"TrackChecks",&result));
	REQUIRE(result.eType == QuadooVM::Bool && result.fVal);
	Check(control->QueryInterface(&native));
	Check(native->GetHandle(&window));
	REQUIRE(SendMessageW(window,TBM_GETPOS,0,0) == 150000);
	REQUIRE((GetWindowLongW(window,GWL_STYLE) & (TBS_VERT | TBS_BOTH | TBS_NOTICKS)) == (TBS_VERT | TBS_BOTH | TBS_NOTICKS));
	hr = S_OK;
Cleanup:
	QVMClearVariant(&result);
	if(vm)
	{
		vm->Unload();
	}
	if(form)
	{
		form->Destroy();
	}
	return hr;
}
