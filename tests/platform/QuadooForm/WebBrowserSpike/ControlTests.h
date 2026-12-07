#pragma once

#include "..\..\..\..\platform\QuadooForm\QuadooForm\WebBrowserAutomation.h"
#include "Library\Util\StackBSTR.h"

static HRESULT FindProperty(IQuadooComponent* component, PCWSTR property, IQuadooProperties** values, UINT* index)
{
	HRESULT hr;
	TStackRef<IQuadooProperties> props;
	TStackRef<IQuadooPropertyDescriptors> descriptors;
	UINT count;
	Check(component->GetProperties(&props));
	Check(props->GetDescriptors(&descriptors));
	Check(descriptors->GetCount(&count));
	for(*index = 0; *index < count; (*index)++)
	{
		TStackRef<IQuadooPropertyDescriptor> descriptor;
		CRString name;
		Check(descriptors->GetAt(*index, &descriptor));
		Check(descriptor->GetName(&name));
		if(name == RSTRING_CAST(property))
			break;
	}
	CheckIf(*index == count, DISP_E_MEMBERNOTFOUND);
	*values = props.Detach();
Cleanup:
	return hr;
}

static HRESULT SetBrowserSource(IQuadooComponent* browser, PCWSTR property, RSTRING text)
{
	HRESULT hr;
	TStackRef<IQuadooProperties> values;
	UINT index;
	Check(FindProperty(browser, property, &values, &index));
	Check(values->SetValueString(index, text));
Cleanup:
	return hr;
}

class CBrowserControlTests : public CBaseUnknown, public IQuadooEventsBinder, public IQuadooDelegate
{
public:
	UINT loads;
	UINT errors;
	UINT links;
	UINT submits;
	HRESULT error;
	INT status;
	CRString eventURL;
	CRString action;
	CRString method;
	TStackRef<IQuadooControl> browser;
	TStackRef<IQuadooControl> label;
	BOOL destroyOnSubmit;
	BOOL nestedSubmit;

	CBrowserControlTests() :
		loads(0),
		errors(0),
		links(0),
		submits(0),
		error(S_OK),
		status(0),
		destroyOnSubmit(FALSE),
		nestedSubmit(FALSE)
	{
	}

	IMP_BASE_UNKNOWN
	BEGIN_UNK_MAP
		UNK_INTERFACE(IQuadooEventsBinder)
		UNK_INTERFACE(IQuadooDelegate)
	END_UNK_MAP

	STDMETHOD(BindEvent)(RSTRING, IQuadooDelegate** delegate)
	{
		SetInterface(*delegate, static_cast<IQuadooDelegate*>(this));
		return S_OK;
	}

	STDMETHOD(PostBind)(IQuadooControl* root)
	{
		HRESULT hr;
		TStackRef<IQuadooControlContainer> container;
		Check(root->QueryInterface(IID_PPV_ARGS(&container)));
		Check(container->FindControl(RSTRING_CAST(L"Browser"), &browser));
		Check(container->FindControl(RSTRING_CAST(L"Result"), &label));
	Cleanup:
		return hr;
	}

	STDMETHOD(Invoke)(IQuadooEventArgs* args)
	{
		HRESULT hr;
		CRString name;
		Check(args->GetEventName(&name));
		if(name == RSTRING_CAST(L"OnLoad") || name == RSTRING_CAST(L"OnLoadError"))
		{
			eventURL = static_cast<RSTRING>(NULL);
			Check(args->GetString(0, &eventURL));
			if(name == RSTRING_CAST(L"OnLoadError"))
			{
				INT code;
				errors++;
				Check(args->GetInt(1, &code));
				error = code;
				Check(args->GetInt(2, &status));
				printf("  control OnLoadError: %ls 0x%08lx http=%d\n", eventURL.c_wstr(), error, status);
			}
			else
			{
				loads++;
				error = S_OK;
				status = 0;
				printf("  control OnLoad: %ls\n", eventURL.c_wstr());
			}
		}
		else if(name == RSTRING_CAST(L"OnHyperlink"))
		{
			links++;
		}
		else if(name == RSTRING_CAST(L"OnSubmit"))
		{
			TStackRef<CScriptSubmit> input;
			TStackRef<CScriptLabel> resultLabel;
			QuadooVM::QVARIANT result = {QuadooVM::Null};
			submits++;
			action = static_cast<RSTRING>(NULL);
			method = static_cast<RSTRING>(NULL);
			Check(args->GetString(0, &action));
			Check(args->GetString(1, &method));
			if(destroyOnSubmit)
			{
				Check(browser->Destroy());
				goto Cleanup;
			}
			if(nestedSubmit)
			{
				TStackRef<IQuadooEventObjectArgs> objects;
				TStackRef<IUnknown> object;
				TStackRef<IHTMLFormElement> native;
				Check(args->QueryInterface(IID_PPV_ARGS(&objects)));
				Check(objects->GetObject(2, &object));
				Check(object.QueryInterface(&native));
				native->submit();
			}
			input.Attach(__new CScriptSubmit(args));
			CheckAlloc(input);
			resultLabel.Attach(__new CScriptLabel(label));
			CheckAlloc(resultLabel);
			hr = RunFixtureScript(L"OnSubmit", input, resultLabel, &result);
			QVMClearVariant(&result);
			Check(hr);
		}
	Cleanup:
		return hr;
	}

	HRESULT Wait(UINT before, BOOL success, INT expectedStatus)
	{
		HRESULT hr = S_OK;
		for(UINT trial = 0; trial < 120 && loads + errors == before; trial++)
			Pump(45);
		CheckIf(loads + errors != before + 1, HRESULT_FROM_WIN32(ERROR_TIMEOUT));
		if(success)
		{
			CheckIf(FAILED(error), error);
		}
		else
		{
			BOOL matchesStatus = expectedStatus < 0 ? (!status || status == -expectedStatus) : status == expectedStatus;
			CheckIf(!matchesStatus || SUCCEEDED(error), E_FAIL);
		}
	Cleanup:
		return hr;
	}
};

static HRESULT CreateBrowserForm(CBrowserControlTests* tests, QuadooForm::ContextMode mode, BOOL dualSource,
	IQuadooControl** root)
{
	HRESULT hr;
	TStackRef<IJSONValue> value;
	TStackRef<IJSONObject> definition;
	TStackRef<IQuadooConstructionContext> context;
	QuadooForm::ContextOptions options = {sizeof(options)};
	static const WCHAR source[] = L"{\"type\":\"Form\",\"name\":\"WebBrowserTest\",\"properties\":{\"Width\":440,\"Height\":370},"
		L"\"children\":[{\"type\":\"WebBrowser\",\"name\":\"Browser\","
		L"\"events\":{\"OnLoad\":\"Load\",\"OnLoadError\":\"Error\",\"OnHyperlink\":\"Click\",\"OnSubmit\":\"Submit\"}},"
		L"{\"type\":\"Label\",\"name\":\"Result\",\"properties\":{\"Caption\":\"Waiting\",\"Top\":220}}]}";
	static const WCHAR invalid[] = L"{\"type\":\"Form\",\"name\":\"WebBrowserTest\","
		L"\"children\":[{\"type\":\"WebBrowser\",\"name\":\"Browser\",\"properties\":{\"URL\":\"http://localhost\", \"HTML\":\"test\"}}]}";
	options.Mode = mode;
	options.DPI = 96;
	options.pBinder = tests;
	Check(QuadooCreateConstructionContext(&options, &context));
	Check(JSONParse(NULL, dualSource ? invalid : source, dualSource ? StaticLength(invalid) : StaticLength(source), &value));
	Check(value->GetObject(&definition));
	Check(QuadooCreateControl(context, NULL, definition, root));
Cleanup:
	return hr;
}

static HRESULT BrowserDocument(IQuadooControl* browser, IHTMLDocument2** document)
{
	HRESULT hr;
	TStackRef<IQuadooMSHTMLBrowser> automation;
	TStackRef<IDispatch> dispatch;
	TStackRef<IHTMLElement> root;
	TStackRef<IDispatch> owner;
	Check(browser->QueryInterface(IID_PPV_ARGS(&automation)));
	Check(automation->GetDOMDispatch(&dispatch));
	CheckIf(!dispatch, E_UNEXPECTED);
	Check(dispatch.QueryInterface(&root));
	Check(root->get_document(&owner));
	Check(owner.QueryInterface(document));
Cleanup:
	return hr;
}

static HRESULT LoadBrowserURL(CBrowserControlTests* tests, USHORT port, PCWSTR path, BOOL success, INT expectedStatus,
	PCWSTR scheme = L"http")
{
	HRESULT hr;
	CRString address;
	UINT before = tests->loads + tests->errors;
	Check(RStrFormatW(&address, L"%ls://127.0.0.1:%u%ls", scheme, port, path));
	Check(SetBrowserSource(tests->browser, L"URL", address));
	Check(tests->Wait(before, success, expectedStatus));
Cleanup:
	return hr;
}

static HRESULT ProbePreview()
{
	HRESULT hr;
	TStackRef<IQuadooControl> root;
	TStackRef<IQuadooControl> copy;
	TStackRef<IQuadooControlContainer> container;
	TStackRef<IQuadooControl> control;
	TStackRef<IQuadooMSHTMLBrowser> automation;
	TStackRef<IQuadooFormSerializer> serializer;
	TStackRef<IJSONObject> saved;
	TStackRef<IQuadooConstructionContext> context;
	TStackRef<IQuadooProperties> properties;
	TStackRef<IDispatch> dispatch;
	CRString value;
	UINT index;
	QuadooForm::ContextOptions options = {sizeof(options)};
	options.Mode = QuadooForm::Preview;
	options.DPI = 144;
	Check(CreateBrowserForm(NULL, QuadooForm::Preview, FALSE, &root));
	Check(root.QueryInterface(&container));
	Check(container->FindControl(RSTRING_CAST(L"Browser"), &control));
	Check(SetBrowserSource(control, L"HTML", RSTRING_CAST(L"<p>preview</p>")));
	Pump(60);
	Check(control.QueryInterface(&automation));
	CheckIf(automation->GetDOMDispatch(&dispatch) != S_FALSE || dispatch, E_FAIL);
	Check(QuadooGetFormSerializer(&serializer));
	Check(serializer->Serialize(root, &saved));
	Check(QuadooCreateConstructionContext(&options, &context));
	Check(QuadooCreateControl(context, NULL, saved, &copy));
	container.Release();
	control.Release();
	Check(copy.QueryInterface(&container));
	Check(container->FindControl(RSTRING_CAST(L"Browser"), &control));
	Check(FindProperty(control, L"HTML", &properties, &index));
	Check(properties->GetValueString(index, &value));
	CheckIf(!(value == RSTRING_CAST(L"<p>preview</p>")), E_FAIL);
	puts("  preview stayed inert and the HTML property round-tripped through JSON");
Cleanup:
	if(copy)
		copy->Destroy();
	if(root)
		root->Destroy();
	return hr;
}

static HRESULT ProbeBrowserControl(CFixtureServer* server, PCWSTR certificateURL)
{
	HRESULT hr;
	TStackRef<CBrowserControlTests> tests;
	TStackRef<IQuadooControl> form;
	TStackRef<IQuadooWebBrowser> browser;
	TStackRef<IQuadooMSHTMLBrowser> automation;
	TStackRef<IQuadooWinControl> window;
	TStackRef<IHTMLDocument2> document;
	CRString location;
	CRString markup;
	CRString caption;
	HWND windowHandle;
	LONG network = server->Actions();
	tests.Attach(__new CBrowserControlTests);
	CheckAlloc(tests);
	{
		TStackRef<IQuadooControl> invalid;
		CheckIf(SUCCEEDED(CreateBrowserForm(NULL, QuadooForm::Runtime, TRUE, &invalid)), E_FAIL);
	}
	Check(CreateBrowserForm(tests, QuadooForm::Runtime, FALSE, &form));
	Check(tests->browser->QueryInterface(IID_PPV_ARGS(&browser)));
	Check(tests->browser->QueryInterface(IID_PPV_ARGS(&automation)));
	Check(form.QueryInterface(&window));
	Check(window->GetHandle(&windowHandle));
	ShowWindow(windowHandle, SW_SHOW);
	SetForegroundWindow(windowHandle);
	if(certificateURL)
	{
		Check(SetBrowserSource(tests->browser, L"URL", RSTRING_CAST(certificateURL)));
		Check(tests->Wait(0, FALSE, 0));
		CheckIf(tests->error == INET_E_UNKNOWN_PROTOCOL, E_FAIL);
		goto Cleanup;
	}
	Check(ProbePreview());
	SetForegroundWindow(windowHandle);

	Check(RStrFormatW(&markup, L"<html><head><base href='http://127.0.0.1:%u/'></head><body>%hs</body></html>",
		server->Port(), SPIKE_FORMS_BODY));
	Check(SetBrowserSource(tests->browser, L"HTML", markup));
	Check(tests->Wait(0, TRUE, 0));
	Check(browser->GetLocation(&location));
	CheckIf(!location.IsEmpty(), E_FAIL);
	Check(BrowserDocument(tests->browser, &document));
	Check(ProbeDOM(document));
	Check(ActivateElement(document, L"username", TRUE));
	Pump(150);
	printf("  control inline submit count=%u action=%ls method=%ls\n", tests->submits,
		tests->action.IsEmpty() ? L"" : tests->action.c_wstr(), tests->method.IsEmpty() ? L"" : tests->method.c_wstr());
	CheckIf(tests->submits != 1 || !(tests->action == RSTRING_CAST(L"/action")) ||
		!(tests->method == RSTRING_CAST(L"POST")), E_FAIL);
	Check(LabelText(tests->label, NULL, caption));
	CheckIf(!(caption == RSTRING_CAST(L"Ada, 37")), E_FAIL);
	{
		QuadooVM::QVARIANT result = {QuadooVM::Null};
		HRESULT script = RunPageMethod(document, RSTRING_CAST(L"AddForm"), NULL, &result);
		QVMClearVariant(&result);
		Check(script);
	}
	Check(ActivateElement(document, L"sendDynamic", TRUE));
	Pump(150);
	CheckIf(tests->submits != 2, E_FAIL);
	{
		TStackRef<IHTMLElement> element;
		TStackRef<IHTMLFormElement> native;
		Check(FindElement(document, L"first", &element));
		Check(element.QueryInterface(&native));
		native->submit();
		Pump(150);
		CheckIf(tests->submits != 2 || server->Actions() != network, E_FAIL);
	}
	{
		QuadooVM::QVARIANT result = {QuadooVM::Null};
		RunPageMethod(document, RSTRING_CAST(L"SubmitToFrame"), NULL, &result);
		QVMClearVariant(&result);
		Pump(150);
		CheckIf(tests->submits != 2 || server->Actions() != network, E_FAIL);
	}
	document.Release();
	Check(LoadBrowserURL(tests, server->Port(), L"/redirect", TRUE, 0));
	location = static_cast<RSTRING>(NULL);
	Check(browser->GetLocation(&location));
	CheckIf(!StrStrW(location.c_wstr(), L"/ok"), E_FAIL);
	Check(LoadBrowserURL(tests, server->Port(), L"/missing", FALSE, 404));
	Check(LoadBrowserURL(tests, server->Port(), L"/empty", FALSE, -204));
	Check(LoadBrowserURL(tests, server->Port(), L"/bare304", FALSE, -304));
	Check(LoadBrowserURL(tests, server->Port(), L"/binary", FALSE, 200));
	Check(LoadBrowserURL(tests, server->Port(), L"/tls", FALSE, 0, L"https"));
	Check(LoadBrowserURL(tests, server->Port(), L"/cached", TRUE, 0));
	Check(LoadBrowserURL(tests, server->Port(), L"/ok", TRUE, 0));
	Check(LoadBrowserURL(tests, server->Port(), L"/cached", TRUE, 0));
	CheckIf(server->CacheRequests() != 1, E_FAIL);
	Check(LoadBrowserURL(tests, server->Port(), L"/revalidate", TRUE, 0));
	Check(LoadBrowserURL(tests, server->Port(), L"/ok", TRUE, 0));
	Check(LoadBrowserURL(tests, server->Port(), L"/revalidate", TRUE, 0));
	CheckIf(!server->Revalidations(), E_FAIL);
	{
		CRString slow;
		UINT before = tests->loads + tests->errors;
		Check(RStrFormatW(&slow, L"http://127.0.0.1:%u/slow", server->Port()));
		Check(SetBrowserSource(tests->browser, L"URL", slow));
		for(UINT n = 0; n < 40 && !server->SlowRequests(); n++)
			Pump(15);
		CheckIf(!server->SlowRequests(), E_FAIL);
		Check(LoadBrowserURL(tests, server->Port(), L"/ok", TRUE, 0));
		Pump(250);
		CheckIf(tests->loads + tests->errors != before + 1 || !StrStrW(tests->eventURL.c_wstr(), L"/ok"), E_FAIL);
	}

	Check(LoadBrowserURL(tests, server->Port(), L"/forms", TRUE, 0));
	Check(BrowserDocument(tests->browser, &document));
	{
		UINT before = tests->loads + tests->errors;
		UINT links = tests->links;
		Check(ActivateElement(document, L"linkText", FALSE));
		Check(tests->Wait(before, TRUE, 0));
		CheckIf(tests->links != links + 1 || !StrStrW(tests->eventURL.c_wstr(), L"/next"), E_FAIL);
		TStackRef<IQuadooProperties> properties;
		CRString configured;
		UINT index;
		Check(FindProperty(tests->browser, L"URL", &properties, &index));
		Check(properties->GetValueString(index, &configured));
		CheckIf(!StrStrW(configured.c_wstr(), L"/forms"), E_FAIL);
	}
	document.Release();

	Check(LoadBrowserURL(tests, server->Port(), L"/forms?again", TRUE, 0));
	Check(BrowserDocument(tests->browser, &document));
	{
		CRString popup;
		QuadooVM::QVARIANT result = {QuadooVM::Null};
		LONG requests = server->Actions();
		UINT links = tests->links;
		Check(ActivateElement(document, L"blank", FALSE));
		Check(RStrFormatW(&popup, L"http://127.0.0.1:%u/popup", server->Port()));
		HRESULT opened = RunPageMethod(document, RSTRING_CAST(L"OpenPopup"), popup, &result);
		BOOL blocked = SUCCEEDED(opened) && result.eType == QuadooVM::Bool && result.fVal;
		QVMClearVariant(&result);
		Pump(100);
		CheckIf(!blocked || tests->links != links + 1 || server->Actions() != requests, E_FAIL);
	}
	{
		TStackRef<IHTMLElement> element;
		TStackRef<IHTMLFormElement> native;
		LONG requests = server->Actions();
		CStackBSTR encoding(L"multipart/form-data", StaticLength(L"multipart/form-data"));
		CStackBSTR supported(L"application/x-www-form-urlencoded", StaticLength(L"application/x-www-form-urlencoded"));
		Check(FindElement(document, L"first", &element));
		Check(element.QueryInterface(&native));
		Check(native->put_encoding(encoding));
		Check(ActivateElement(document, L"send", TRUE));
		Pump(100);
		CheckIf(server->Actions() != requests, E_FAIL);
		Check(native->put_encoding(supported));
	}
	tests->nestedSubmit = TRUE;
	{
		UINT before = tests->loads + tests->errors;
		LONG posts = server->ExpectedPosts();
		Check(ActivateElement(document, L"send", TRUE));
		Check(tests->Wait(before, TRUE, 0));
		CheckIf(server->ExpectedPosts() != posts + 1, E_FAIL);
	}
	document.Release();
	Check(LoadBrowserURL(tests, server->Port(), L"/forms", TRUE, 0));
	Check(BrowserDocument(tests->browser, &document));
	tests->destroyOnSubmit = TRUE;
	Check(ActivateElement(document, L"send", FALSE));
	Pump(150);
	{
		QuadooForm::ComponentState state;
		Check(tests->browser->GetState(&state));
		CheckIf(state != QuadooForm::Destroyed, E_FAIL);
	}
Cleanup:
	if(form)
		form->Destroy();
	Pump(150);
	return hr;
}
