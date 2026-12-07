#pragma once

static HRESULT WebBrowserScriptTests()
{
	HRESULT hr;
	TStackRef<IQuadooForm> form;
	TStackRef<IJSONObject> definition;
	TStackRef<IQuadooControl> browser;
	TStackRef<AQVM::CComponentObject> wrapper;
	TStackRef<IQuadooInstanceLoader> loader;
	TStackRef<IQuadooVM> vm;
	TStackRef<IQuadooObject> exception;
	CMemoryStream code;
	CCompilerStatus compiler;
	QuadooVM::QVARIANT result = {QuadooVM::Null};
	HRESULT registered;
	MSG message;
	const DWORD start = GetTickCount();
	static const WCHAR program[] = L"WebBrowserTests";
	static const WCHAR script[] =
		L"function LoadMarkup() {"
		L" Browser.HTML = \"<html><body><script>function Echo(s){return s;}</script></body></html>\";"
		L" return Browser.URL == \"\" && Browser.Location == \"\";"
		L"}\n"
		L"function CheckPage() {"
		L" Browser.DOM.className = \"checked\";"
		L" return Browser.Script.Echo(\"wrapped\") == \"wrapped\" && Browser.DOM.className == \"checked\""
		L" && Browser.DOM.tagName == \"HTML\" && Browser.Location == \"\";"
		L"}\n";

	Check(AQVM::ParseObject(SLP(L"{\"type\":\"Form\",\"name\":\"WebBrowserScripts\","
		L"\"children\":[{\"type\":\"WebBrowser\",\"name\":\"Browser\"}]}"), &definition));
	Check(QuadooCreateForm(NULL, NULL, definition, &form));
	Check(form->FindControl(RSTRING_CAST(L"Browser"), &browser));
	Check(AQVM::NewComponentObject(NULL, browser, &wrapper));
	Check(QuadooParseTextToStream(SLP(L"WebBrowserTests.quadoo"), SLP(script), 0, &code, NULL, &compiler));
	Check(QVMCreateLoader(NULL, &loader));
	Check(loader->AddInstance(RSTRING_CAST(program), NULL, &code, code.DataRemaining(), NULL));
	Check(loader->LoadVM(RSTRING_CAST(program), &registered, &vm));
	Check(vm->AddGlobal(RSTRING_CAST(L"Browser"), wrapper));
	Check(vm->RunConstructor(&exception));
	REQUIRE(!exception);
	Check(Call(vm, L"LoadMarkup", &result));
	REQUIRE(result.eType == QuadooVM::Bool && result.fVal);
	QVMClearVariant(&result);
	do
	{
		while(PeekMessageW(&message, NULL, 0, 0, PM_REMOVE))
		{
			TranslateMessage(&message);
			DispatchMessageW(&message);
		}
		Check(wrapper->GetProperty(vm, RSTRING_CAST(L"DOM"), &result));
		if(result.eType == QuadooVM::Object)
			break;
		QVMClearVariant(&result);
		MsgWaitForMultipleObjects(0, NULL, FALSE, 20, QS_ALLINPUT);
	} while(GetTickCount() - start < 5000);
	REQUIRE(result.eType == QuadooVM::Object);
	QVMClearVariant(&result);
	Check(Call(vm, L"CheckPage", &result));
	REQUIRE(result.eType == QuadooVM::Bool && result.fVal);
	hr = S_OK;
Cleanup:
	QVMClearVariant(&result);
	if(vm)
		vm->Unload();
	if(form)
		form->Destroy();
	return hr;
}
