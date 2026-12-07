#pragma once

static HRESULT GeneratedBrowserStringLiteral(RSTRING text, CRString& literal)
{
	HRESULT hr;
	TStackRef<IJSONValue> value;
	CMemoryStream encoded;
	Check(JSONCreateString(text, &value));
	Check(JSONSerialize(value, &encoded));
	Check(RStrCreateW(static_cast<INT>(encoded.TDataRemaining<WCHAR>()), encoded.TGetReadPtr<WCHAR>(), &literal));
Cleanup:
	return hr;
}

static HRESULT PublishedLegacyDebugHosts()
{
	HRESULT hr;
	WCHAR runtime[MAX_PATH];
	CRString directory;
	HWND window = NULL;
	PCWSTR leaf;
	CheckIf(!GetModuleFileNameW(NULL, runtime, ARRAYSIZE(runtime)), HrEnsureLastError());
	leaf = TStrRChr(runtime, L'\\');
	CheckIf(!leaf, E_FAIL);
	Check(RStrCreateW(static_cast<INT>(leaf - runtime), runtime, &directory));
	window = CreateWindowExW(0, L"STATIC", NULL, 0, 0, 0, 0, 0, HWND_MESSAGE, NULL, GetModuleHandleW(NULL), NULL);
	CheckIf(!window, HrEnsureLastError());
	Check(LegacyDebuggerSmoke(directory, L"QVMDbg.exe", window));
	Check(LegacyDebuggerSmoke(directory, L"WQVMDbg.exe", window));
Cleanup:
	if(window)
	{
		DestroyWindow(window);
	}
	return hr;
}

static HRESULT WebBrowserGeneratedApplication(PCWSTR scratch, BOOL debugging)
{
	HRESULT hr;
	TStackRef<IJSONObject> project;
	TStackRef<IJSONObject> entry;
	TStackRef<IJSONObject> metadata;
	TStackRef<IJSONObject> definition;
	TStackRef<IJSONObject> browser;
	TStackRef<IJSONObject> timer;
	TStackRef<IJSONArray> files;
	TStackRef<IJSONArray> children;
	TStackRef<IJSONArray> components;
	TStackRef<IJSONValue> value;
	TStackRef<IQuadooDebugTree> tree;
	CRString folder;
	CRString projectPath;
	CRString sourcePath;
	CRString definitionPath;
	CRString proofPath;
	CRString errorPath;
	CRString proofLiteral;
	CRString errorLiteral;
	CRString source;
	CRString definitionText;
	CRString prefix;
	CRString handlers;
	CRString combined;
	CRString identity;
	CRString runtimeDirectory;
	CRString executable;
	CRString diagnostic;
	CRString hiddenSource;
	CRString hiddenDefinition;
	CRString proof;
	CRString hostDirectory;
	CRString hostSource;
	CRString host;
	StudioSource::Result generated;
	StudioApplication::CApplicationDebugData application;
	CMemoryStream code;
	CMemoryStream debug;
	CMemoryStream breakpoints;
	CApplicationDebugTestStatus status;
	CQuadooDebugSession debugger(TRUE);
	GUID unitID;
	WCHAR runtime[MAX_PATH];
	HWND window = NULL;
	INT port;
	ULONG written;
	DWORD count = 2;
	DWORD lines[2];
	BOOL movedSource = FALSE;
	BOOL movedDefinition = FALSE;
	PCWSTR closing;
	PCWSTR leaf;

	Check(RStrFormatW(&folder, L"%ls\\WebBrowser %ls", scratch, debugging ? L"Debug" : L"Generated"));
	CheckIf(!CreateDirectoryW(folder.c_wstr(), NULL), HrEnsureLastError());
	Check(RStrFormatW(&projectPath, L"%r\\BrowserApplication.qsproj", static_cast<RSTRING>(folder)));
	Check(RStrFormatW(&sourcePath, L"%r\\MainForm.quadoo", static_cast<RSTRING>(folder)));
	Check(RStrFormatW(&definitionPath, L"%r\\MainForm.qform.json", static_cast<RSTRING>(folder)));
	Check(RStrFormatW(&proofPath, L"%r\\webbrowser-proof.txt", static_cast<RSTRING>(folder)));
	Check(RStrFormatW(&errorPath, L"%r\\webbrowser-error.txt", static_cast<RSTRING>(folder)));
	Check(GeneratedBrowserStringLiteral(proofPath, proofLiteral));
	Check(GeneratedBrowserStringLiteral(errorPath, errorLiteral));
	Check(JSONCreateObject(&project));
	Check(QFD::PutString(project, L"target", RSTRING_CAST(L"application")));
	Check(QFD::PutString(project, L"args", RSTRING_CAST(L"")));
	Check(QFD::PutString(project, L"startDir", RSTRING_CAST(L".\\")));
	Check(CreateApplicationFixture(project, projectPath.c_wstr()));
	Check(project->FindNonNullValueW(L"files", &value));
	Check(value->GetArray(&files));
	value.Release();
	Check(files->GetObject(0, &entry));
	Check(entry->FindNonNullValueW(L"designer", &value));
	Check(value->GetObject(&metadata));
	value.Release();
	Check(ReadText(sourcePath.c_wstr(), source));
	Check(ReadText(definitionPath.c_wstr(), definitionText));
	Check(QFD::Parse(definitionText.c_wstr(), RStrLen(definitionText), &definition));
	Check(QFD::Parse(SLP(L"{\"type\":\"WebBrowser\",\"name\":\"Browser\","
		L"\"id\":\"{E14D55BE-5C3E-4A89-B572-4383D3F6A101}\","
		L"\"properties\":{\"Width\":300,\"Height\":180,\"HTML\":\"<html><body><script>function Echo(s){return s;}</script></body></html>\"},"
		L"\"events\":{\"OnLoad\":\"PageLoaded\",\"OnLoadError\":\"LoadFailed\"}}"), &browser));
	Check(QFD::Parse(SLP(L"{\"type\":\"Timer\",\"name\":\"Deadline\","
		L"\"id\":\"{E14D55BE-5C3E-4A89-B572-4383D3F6A102}\","
		L"\"properties\":{\"Interval\":5000,\"Enabled\":true},\"events\":{\"OnTimer\":\"TimedOut\"}}"), &timer));
	Check(JSONCreateArray(&children));
	Check(JSONWrapObject(browser, &value));
	Check(children->Add(value));
	value.Release();
	Check(JSONWrapArray(children, &value));
	Check(definition->AddValueW(L"children", value));
	value.Release();
	Check(JSONCreateArray(&components));
	Check(JSONWrapObject(timer, &value));
	Check(components->Add(value));
	value.Release();
	Check(JSONWrapArray(components, &value));
	Check(definition->AddValueW(L"components", value));
	value.Release();
	Check(RStrFormatW(&handlers,
		L"\r\n\tproperty var Checked;\r\n"
		L"\tvirtual function PageLoaded(args)\r\n\t{\r\n"
		L"\t\tif(Checked)\r\n\t\t{\r\n\t\t\treturn true;\r\n\t\t}\r\n"
		L"\t\tChecked = true;\r\n\t\tDeadline.Enabled = false;\r\n"
		L"\t\ttry\r\n\t\t{\r\n"
		L"\t\t\tBrowser.DOM.className = \"quadoo-generated\";\r\n"
		L"\t\t\tvar echoed = Browser.Script.Echo(\"generated-app\");\r\n"
		L"\t\t\tvar css = Browser.DOM.className;\r\n\t\t\tvar tag = Browser.DOM.tagName;\r\n"
		L"\t\t\tif(echoed == \"generated-app\" && css == \"quadoo-generated\" && tag == \"HTML\" && Browser.Location == \"\")\r\n\t\t\t{\r\n"
		L"\t\t\t\tHost.WriteTextFile(echoed + \"|\" + css + \"|\" + tag + \"|\" + Browser.Location, %ls);\r\n\t\t\t}\r\n"
		L"\t\t}\r\n\t\tcatch(error)\r\n\t\t{\r\n\t\t\tHost.WriteTextFile(error, %ls);\r\n\t\t}\r\n"
		L"\t\tForm.Close();\r\n\t\treturn true;\r\n\t}\r\n"
		L"\tvirtual function LoadFailed(args)\r\n\t{\r\n"
		L"\t\tHost.WriteTextFile(\"Browser load failed\", %ls);\r\n\t\tForm.Close();\r\n\t\treturn true;\r\n\t}\r\n"
		L"\tvirtual function TimedOut(args)\r\n\t{\r\n"
		L"\t\tDeadline.Enabled = false;\r\n\t\tHost.WriteTextFile(\"Browser load timed out\", %ls);\r\n"
		L"\t\tForm.Close();\r\n\t\treturn true;\r\n\t}\r\n",
		proofLiteral.c_wstr(), errorLiteral.c_wstr(), errorLiteral.c_wstr(), errorLiteral.c_wstr()));
	closing = TStrRChr(source.c_wstr(), L'}');
	CheckIf(!closing, E_FAIL);
	Check(RStrCreateW(static_cast<INT>(closing - source.c_wstr()), source.c_wstr(), &prefix));
	Check(RStrFormatW(&combined, L"%ls%ls%ls", prefix.c_wstr(), handlers.c_wstr(), closing));
	Check(AQVM::StringField(metadata, L"unitId", &identity));
	Check(CLSIDFromString(const_cast<PWSTR>(identity.c_wstr()), &unitID));
	Check(StudioSource::Prepare(combined, RSTRING_CAST(L"MainForm"), unitID, metadata, definition, RSTRING_CAST(L"PageLoaded"), generated));
	Check(Text::SaveToFile(generated.text.c_wstr(), RStrLen(generated.text), sourcePath.c_wstr()));
	Check(JSONWrapObject(generated.metadata, &value));
	Check(entry->AddValueW(L"designer", value));
	value.Release();
	{
		CMemoryStream json;
		Check(JSONSerializeObject(definition, &json));
		Check(Text::SaveToFile(json.TGetReadPtr<WCHAR>(), static_cast<INT>(json.TDataRemaining<WCHAR>()), definitionPath.c_wstr()));
	}
	Check(SaveStudioProject(project, projectPath.c_wstr()));
	CheckIf(!GetModuleFileNameW(NULL, runtime, ARRAYSIZE(runtime)), HrEnsureLastError());
	leaf = TStrRChr(runtime, L'\\');
	CheckIf(!leaf, E_FAIL);
	Check(RStrCreateW(static_cast<INT>(leaf - runtime), runtime, &runtimeDirectory));
	if(debugging)
	{
		Check(StudioApplication::CompileDebug(project, projectPath, application, code, debug, &tree, diagnostic));
		REQUIRE(tree && code.DataRemaining() && debug.DataRemaining());
		Check(RStrFormatW(&hostDirectory, L"%r\\Debugger", static_cast<RSTRING>(folder)));
		CheckIf(!CreateDirectoryW(hostDirectory.c_wstr(), NULL), HrEnsureLastError());
		Check(RStrFormatW(&hostSource, L"%r\\AQVMDbg.exe", static_cast<RSTRING>(runtimeDirectory)));
		Check(RStrFormatW(&host, L"%r\\AQVMDbg.exe", static_cast<RSTRING>(hostDirectory)));
		CheckIf(!CopyFileW(hostSource.c_wstr(), host.c_wstr(), TRUE), HrEnsureLastError());
		Check(application.PrepareDependencies(host.c_wstr(), &status, diagnostic));
		lines[0] = DebugTestLine(generated.text.c_wstr(), L"Form = Form.Create(this);");
		lines[1] = DebugTestLine(generated.text.c_wstr(), L"Browser.DOM.className = \"quadoo-generated\";");
		REQUIRE(lines[0] && lines[1]);
		Check(breakpoints.TWrite(&count, 1, &written));
		for(UINT index = 0; index < ARRAYSIZE(lines); index++)
		{
			QUADOO_DEBUG_BREAKPOINT point = {static_cast<DWORD>(RStrLen(sourcePath)), lines[index]};
			Check(breakpoints.TWrite(&point, 1, &written));
			Check(breakpoints.TWrite(sourcePath.c_wstr(), point.cchFile, &written));
		}
	}
	else
	{
		Check(StudioApplication::Build(project, projectPath, runtimeDirectory, executable, diagnostic));
		REQUIRE(GetFileAttributesW(executable.c_wstr()) != INVALID_FILE_ATTRIBUTES);
	}
	Check(RStrFormatW(&hiddenSource, L"%r.hidden", static_cast<RSTRING>(sourcePath)));
	Check(RStrFormatW(&hiddenDefinition, L"%r.hidden", static_cast<RSTRING>(definitionPath)));
	CheckIf(!MoveFileW(sourcePath.c_wstr(), hiddenSource.c_wstr()), HrEnsureLastError());
	movedSource = TRUE;
	CheckIf(!MoveFileW(definitionPath.c_wstr(), hiddenDefinition.c_wstr()), HrEnsureLastError());
	movedDefinition = TRUE;
	if(debugging)
	{
		window = CreateWindowExW(0, L"STATIC", NULL, 0, 0, 0, 0, 0, HWND_MESSAGE, NULL, GetModuleHandleW(NULL), NULL);
		CheckIf(!window, HrEnsureLastError());
		Check(debugger.Initialize());
		Check(DebugTestPort(&port));
		Check(debugger.Start(host.c_wstr(), folder.c_wstr(), NULL, port, application.program.c_wstr(), NULL,
			&code, &debug, &breakpoints, &status, &application.bundle, &diagnostic));
		Check(debugger.AssociateSocket(window));
		Check(WaitDebugTestEvent(debugger, window, TRUE));
		Check(ExpectDebugTestLocation(debugger, sourcePath, lines[0]));
		Check(debugger.SendCommand(QDM_CONTINUE));
		Check(WaitDebugTestEvent(debugger, window, TRUE));
		Check(ExpectDebugTestLocation(debugger, sourcePath, lines[1]));
		Check(debugger.SendCommand(QDM_CONTINUE));
		Check(WaitDebugTestEvent(debugger, window, FALSE));
	}
	else
	{
		Check(RunBuiltApplication(executable, folder.c_wstr()));
	}
	hr = ReadText(proofPath.c_wstr(), proof);
	if(FAILED(hr))
	{
		CRString error;
		if(SUCCEEDED(ReadText(errorPath.c_wstr(), error)))
		{
			Log(error.c_wstr());
		}
		goto Cleanup;
	}
	REQUIRE(proof == RSTRING_CAST(L"generated-app|quadoo-generated|HTML|"));
	REQUIRE(GetFileAttributesW(errorPath.c_wstr()) == INVALID_FILE_ATTRIBUTES);
	REQUIRE(GetFileAttributesW(sourcePath.c_wstr()) == INVALID_FILE_ATTRIBUTES);
	REQUIRE(GetFileAttributesW(definitionPath.c_wstr()) == INVALID_FILE_ATTRIBUTES);
Cleanup:
	debugger.Stop();
	if(window)
	{
		DestroyWindow(window);
	}
	if(movedDefinition)
	{
		MoveFileW(hiddenDefinition.c_wstr(), definitionPath.c_wstr());
	}
	if(movedSource)
	{
		MoveFileW(hiddenSource.c_wstr(), sourcePath.c_wstr());
	}
	if(FAILED(hr) && diagnostic.Length())
	{
		Log(diagnostic.c_wstr());
	}
	return hr;
}
