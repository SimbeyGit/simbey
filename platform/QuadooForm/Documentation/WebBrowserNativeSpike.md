# QuadooForm WebBrowser native spike

The spike reuses QuadooUI’s `CDocObjHost` and hosts an MSHTML DocObject. Inline HTML uses `htmlfile` with `IHTMLDocument2::write` and `close`. For HTTP and HTTPS, use a host-owned URLMON object bind, which returns an MSHTML DocObject and gives QuadooForm the transport result and final HTTP status. The implementation and verification for this phase live in the standalone probe under `tests/platform/QuadooForm/WebBrowserSpike`. [QuadooUI OLE host](../../QuadooUI/QuadooUI/DocObjHost.cpp) · [Probe](../../../tests/platform/QuadooForm/WebBrowserSpike/Probe.cpp)

## Load completion and errors

The `CHTMLHost` baseline returned `S_OK` from `IPersistMoniker::Load` and reached `readyState=complete` for a successful page, a redirect, a server-supplied 404 page, a blank 500 response, a dropped connection and a TLS handshake failure. A callback on the bind context passed to `Load` received zero binding notifications. A wrapper around the supplied URL moniker also received zero `BindToStorage` and `BindToObject` calls. [Baseline trace](../../../tests/results/WebBrowserSpike/navigation-baseline.log)

With `CreateAsyncBindCtx` and a host call to `IMoniker::BindToObject` requesting `IOleObject`, the callback received the final response through `IHttpNegotiate::OnResponse`, redirects through `OnProgress(BINDSTATUS_REDIRECTING)` and the terminal transport result through `OnStopBinding`. `OnObjectAvailable` returned an MSHTML document while its ready state was still `loading`. The host attached its client site at that point and activated the document after the bind succeeded. In the 404 and 500 object-bind cases, URLMON supplied an MSHTML document and `OnStopBinding` itself returned `S_OK`. The recorded HTTP status gave the correct failure. [URL monikers](https://learn.microsoft.com/en-us/windows/win32/com/url-monikers) · [Win32 object-bind trace](../../../tests/results/WebBrowserSpike/owned-bind.log) · [x64 object-bind trace](../../../tests/results/WebBrowserSpike/x64/owned-bind.log)

| Loopback fixture | Result with the host-owned bind |
| --- | --- |
| HTTP 200 | `OnLoad` after bind success and top-level `complete` |
| HTTP 302 to a 200 | One `OnLoad` carrying the final URL |
| HTTP 404, including after a redirect | `OnLoadError`, `0x80190194`, HTTP status `404` |
| HTTP 500 | `OnLoadError`, `0x801901F4`, HTTP status `500` |
| Connection dropped before a response | `OnLoadError`, terminal URLMON result `0x800C0008`, HTTP status `0` |
| HTTPS client talks to a non-TLS endpoint | `OnLoadError`, terminal URLMON result `0x800C0005`, HTTP status `0` |

Wire production completion as a single terminal decision per top-level generation. Start observing `DIID_HTMLDocumentEvents2` when the document becomes available. For HTTP and HTTPS, commit only when the current `IHTMLDocument2` reports `complete`, the current bind has stopped successfully, and the final response is an accepted successful HTML response. Recheck readiness after subscription and after the bind stops to handle either order. Inline HTML needs successful `write` and `close` plus readiness. Cancel the binding on replacement or destruction, ignore stale callbacks and frame completion, and deliver completion after the form’s construction and event binding finish. Check the synchronous and cached bind paths, 204 and 304 handling, unsupported MIME types, and certificate-validation failures in the next native pass. Use TLS defaults and preserve certificate errors. Keep non-HTML objects out of OLE activation.

`OnLoad` retains its read-only `URL` argument and carries the committed document URL after redirects. `OnLoadError` uses read-only `URL` for the attempted address that started the generation, signed 32-bit `ErrorCode` for the HRESULT, and `HTTPStatus` for the final response code or zero if no response arrived. Inline failures carry an empty `URL`. The native fixture constructs the result events through QuadooForm’s typed `CEventArgs`. A failure emits one `OnLoadError`, retires the incomplete document and leaves the configured source properties readable. A user’s hyperlink or form cancellation and a superseded generation produce no terminal event.

## Document location

`Location` can be implemented as a read-only string backed by the committed document’s `IHTMLDocument2::get_URL`. The probe verified the redirect destination both when navigating directly and when following an approved hyperlink. A locally supplied HTML document reports an empty `Location` even though MSHTML internally reports `about:blank`. Return empty while there is no committed document. Store and serialize the configured `HTML` and `URL` through the normal property path.

## Navigation and window creation

| Path exercised | Event and handling observed |
| --- | --- |
| Ordinary anchor click, including an anchor with a nested element | `OnHyperlink` received the resolved destination. The host can follow an approved link through the owned URLMON bind. |
| Enter on a focused anchor | `OnHyperlink` fired through the same document click sink. Focus was on the MSHTML child HWND. |
| Submit-button activation and Enter in a text field | Per-form `OnSubmit` fired. There was no `OnHyperlink`. |
| Direct `IHTMLFormElement::submit()` from inline HTML | Bypassed `OnSubmit`. `IHlinkFrame::Navigate` received the POST and vetoed it before the loopback server saw a request. The native `submit()` call still returned `S_OK`. |
| Page script assigns `location.href` | Reached `IHlinkFrame::Navigate` without `OnHyperlink`. The probe vetoed this unmanaged navigation. |
| Anchor with `target="_blank"` | `OnHyperlink` exposed `_blank`; the host cancelled the click’s default action. |
| Page script calls `window.open` | `INewWindowManager::EvaluateNewWindow` denied the new window. This also worked for a remote page’s parsing-time script, with the client site attached in `OnObjectAvailable`. |

The production host should veto unmanaged requests in `IHlinkFrame::Navigate` and explicitly queue approved current-view links and submissions through the controlled bind. Return `S_FALSE` from `INewWindowManager::EvaluateNewWindow` and block context-menu paths that would open a separate window. Keep `OnHyperlink` tied to anchor activation. Same-document fragments remain an in-place operation. Verify subframe and named-target cases before allowing them. The inline `IInternetHostSecurityManager` experiment received no HTML form policy callback for the tested `submit()` path, so the pre-bind veto is the tested safeguard. [Interaction trace](../../../tests/results/WebBrowserSpike/interactions.log)

## `OnSubmit` contract

| Argument | Type | Behavior |
| --- | --- | --- |
| `Action` | Read-only string | Original HTML action attribute, such as `/action`. Defaults to an empty string when absent. The spike obtained the unexpanded string through `IHTMLElement::getAttribute` with flag `2`. |
| `Method` | Read-only string | Uppercase HTML submission method, with `GET` as the default. |
| `Form` | Read-only Automation object | The submitting `IHTMLFormElement` queried for `IDispatch`, stored as `ValueObject`, and returned by the script adapter through `QVMWrapDispatchObject`. |
| `Cancel` | Writable Boolean | Initially `true` for inline HTML and `false` for URL documents. On callback failure, destruction, or superseding navigation, cancel the original submission. |

Enumerate `IHTMLDocument2::get_forms()` and advise `DIID_HTMLFormElementEvents2` for each form. On `DISPID_HTMLFORMELEMENTEVENTS2_ONSUBMIT`, invoke the handler synchronously and propagate cancellation through `VARIANT_FALSE` and the DOM event’s `returnValue` when available. The probe attached two forms and picked up a JavaScript-inserted third form after rescanning. Reconcile by COM identity after readiness and on supported document mutations. Disconnect removed forms and all old-generation sinks, and run an early rescan on user interaction where mutation notifications are unavailable. The navigation veto covers a new form that submits before it can be advised. [MSHTML `onsubmit`](https://learn.microsoft.com/nl-be/previous-versions/windows/internet-explorer/ie-developer/platform-apis/ff976246%28v%3Dvs.85%29) · [MSHTML attribute access](https://learn.microsoft.com/en-us/previous-versions/windows/internet-explorer/ie-developer/platform-apis/aa752280%28v%3Dvs.85%29) · [Per-form sink fixture](../../../tests/platform/QuadooForm/WebBrowserSpike/Interaction.h)

The actual QuadooScript fixture read `args.Form.username.value` and `args.Form.age.value`, set a QuadooForm `Label.Caption` to `Ada, 37`, and set `args.Cancel = true` for inline HTML. The inline button and Enter cases ran the handler, returned `/action` and `POST`, and made zero requests. The inline second and dynamically inserted forms exercised `GET`. The unhandled native `submit()` path independently made zero requests under the navigation veto.

For an approved submission, authorize only the current document generation and its matching destination, target and request method. Consume that authorization once in `IHlinkFrame::Navigate` and expire it at the end of the originating input dispatch or on an intervening navigation. The native bind callback provided a complete 19-byte URL-encoded POST body in `BINDINFO`. The probe copied it into the owned URLMON bind, and the loopback server received exactly one `POST /action` with `username=Ada&age=37`. Preserve the real method, body, encoding and applicable headers, and cancel uncertain or unsupported targets or request formats. Keep `Action` as the original attribute and use a separately resolved destination for routing. Verify GET routing, multipart and non-default encodings before enabling those variants. [Win32 interaction trace](../../../tests/results/WebBrowserSpike/interactions.log) · [x64 interaction trace](../../../tests/results/WebBrowserSpike/x64/interactions.log)

## Automation and renderer capability

QuadooScript called `Browser.Script.Echo`, read `Browser.DOM.tagName` and wrote `Browser.DOM.className` through the existing `QVMWrapDispatchObject`. Native MSHTML readback confirmed that the write changed the real root element. The receiver-side Automation wrapper lives in the script host. The public additive `IQuadooWebBrowser` can expose renderer-neutral `Location` and `Print`. A private, optional MSHTML capability can expose the two owned dispatch getters to the script adapter. Controls without that capability return `null` for the script and DOM properties. Keep QuadooForm.dll free of QuadooScript imports. Use the current factory, JSON, bounds, DPI and lifetime conventions when registering the control.

## OLE security context

Keep the MSHTML security manager under its normal policy and return a null dispatch from `IDocHostUIHandler::GetExternal`. In both Win32 and x64 fixtures, the document security ID matched URLMON’s default ID for its real URL. The tested `about:blank` document and loopback HTTP page both mapped to zone 3 on this machine. The page observed `window.external == null`, and a remote fixture’s cross-origin `XMLHttpRequest` from `127.0.0.1` to `localhost` was denied. The inline form safeguard is for navigation entering `IHlinkFrame`; resource loads and other page network APIs follow MSHTML’s regular policy. Treat the script/DOM wrappers as interfaces for the owning QuadooScript caller. Avoid putting QuadooScript objects into the page’s globals, outbound COM parameters, or `window.external`.

## Reproduction and next native pass

Build with `tests\platform\QuadooForm\WebBrowserSpike\build.cmd` for Win32 and add `x64` for x64. Run `WebBrowserSpike.exe` for the baseline, `--owned-bind` for status and redirect cases, and `--interactions` for forms, Automation, location and security checks. The harness uses a loopback-only fixture. Build artifacts and captured test logs are under `tests/results/WebBrowserSpike`. The three modes ran on both Win32 and x64. This pass stops at the native spike. Registration, designer and Studio integration, the full lifetime matrix, and interactive printing remain for subsequent implementation and verification.

## Git mirror reproduction

The mirror now includes the registered WebBrowser control and its script/DOM binding test. [The native test solution and runner](../../../tests/platform/QuadooForm/WebBrowserSpike/README.md) use the mirrored OLE helper and the existing prebuilt QuadooScript host test library. They do not require private QuadooScript implementation sources. The standalone Visual Studio 2008 solution builds the matching QuadooForm configuration before the probe. The additional `--control` mode checks the registered control, and `QuadooApplicationTests.exe --webbrowser-only` checks the application binding.
