#include "appearance_settings.hpp"
#include "parametric_panel.hpp"
#include "parametric_test_support.hpp"
#include "window.hpp"
#include <QApplication>
#include <QDialogButtonBox>
#include <QElapsedTimer>
#include <QImage>
#include <QMouseEvent>
#include <QPainter>
#include <QPushButton>
#include <QTemporaryDir>
#include <QThread>
#include <QToolTip>
#include <algorithm>
#include <exception>
#include <iostream>

namespace inspector {
struct ParametricWindowProbe {
    static bool load(Window& window,const std::filesystem::path& path) { return window.load(path); }
    static const auto& document(const Window& window) { return window.document_; }
    static const auto* model(const Window& window) { return window.parametric_->model(); }
    static const auto& authorization(const Window& window) { return window.parametric_->authorizedReductions_; }
    static const auto& pending(const Window& window) { return window.parametric_->result_.authorizationRequests; }
    static const auto& selected(const Window& window) { return window.parametric_->selected_; }
    static Viewport& viewport(Window& window) { return *window.viewport_; }
};
struct ParametricViewportProbe {
    static bool original(const Viewport& view) { return !view.objects_.empty(); }
    static const auto& graphics(const Viewport& view) { return view.parametricDisplay_.objects; }
    static const auto& selected(const Viewport& view) { return view.parametricSelection_; }
    static bool selectionTarget(const Viewport& view) { return view.pickParametric_; }
    static auto graphicCount(const Viewport& view,ParametricGraphic kind) {
        return std::ranges::count_if(graphics(view),[&](const auto& object) { return object.graphic==kind; });
    }
};
}

using namespace inspector;
using namespace inspector::parametric_test;
namespace {
using WindowState=ParametricWindowProbe;
using ViewState=ParametricViewportProbe;
using Mode=ParametricMode;
using Graphic=ParametricGraphic;
using Role=ConstructiveRole;

template<class T>
T& widget(QObject& window,const char* name) {
    auto* result=window.findChild<T*>(name);
    require(result,std::string("missing widget ")+name);
    return *result;
}
void click(QObject& window,const char* name) { widget<QPushButton>(window,name).click(); }
void layer(Window& window,Mode mode) { widget<QComboBox>(window,"parametricMode").setCurrentIndex(static_cast<int>(mode)); }
void visibility(Window& window,const char* name,bool enabled) { widget<QAction>(window,name).setChecked(enabled); }
bool quality(Window& window,const char* value) { return widget<QLabel>(window,"parametricQuality").text()==value; }
void settle(int milliseconds=0) {
    QElapsedTimer elapsed;
    elapsed.start();
    do {
        QApplication::processEvents();
        if(milliseconds) QThread::msleep(8);
    } while(elapsed.elapsed()<milliseconds);
}
template<class Callback>
void modal(const std::function<void()>& trigger,Callback&& respond) {
    bool responded=false;
    std::exception_ptr exception;
    QTimer::singleShot(0,qApp,[&] {
        auto* dialog=qobject_cast<QDialog*>(QApplication::activeModalWidget());
        if(!dialog) return;
        responded=true;
        try { respond(*dialog); }
        catch(...) { exception=std::current_exception();dialog->reject(); }
    });
    trigger();
    if(exception) std::rethrow_exception(exception);
    require(responded,"expected an actual modal dialog");
}
void setAuto(Window& window,bool value,bool accept=true,bool defaults=false) {
    modal([&]{ widget<QAction>(window,"settingsAction").trigger(); },[&](QDialog& dialog) {
        auto& automatic=widget<QCheckBox>(dialog,"parametriseOnLoad");
        automatic.setChecked(value);
        if(defaults) {
            click(dialog,"defaultValues");
            require(!automatic.isChecked(),"S06 factory Reset restores OFF");
        }
        widget<QDialogButtonBox>(dialog,"appearanceButtons").button(accept?QDialogButtonBox::Ok:QDialogButtonBox::Cancel)->click();
    });
}
bool savedAutomatic() {
    QSettings preferences(QSettings::IniFormat,QSettings::UserScope,"BIBimDev","GEO-Visualiser");
    preferences.setFallbacksEnabled(false);
    return parametriseOnLoad(preferences);
}
constexpr auto authorizationRequired="AUTHORIZATION REQUIRED";
template<class Callback>
void authorizationRequest(Window& window,const std::function<void()>& trigger,Callback&& respond) {
    modal(trigger,[&](QDialog& dialog) {
        require(dialog.objectName()=="conservativeAuthorization" &&
                widget<QLabel>(dialog,"authorizationReference").text()==QString(s6)+"  ·  R[0]",
                "informed request identifies the actual current specimen and reference");
        auto& values=widget<QPlainTextEdit>(dialog,"authorizationEvidence");
        for(const auto* value:{"51,300,000 mm³","220 × 855 mm","+Y · 300 mm","56,430,000 mm³",
                              "5,130,000 mm³","10.000 %","2,565,000 mm³","−U max 20 mm","+U max 20 mm"})
            require(values.toPlainText().contains(value),std::string("S6 engineering request value ")+value);
        widget<QCheckBox>(dialog,"authorizationPrecision").setChecked(true);
        require(!values.toPlainText().contains("51,300,000 mm³") &&
                values.toPlainText().contains("Increase relative to Ri"),"full-precision evidence available");
        widget<QCheckBox>(dialog,"authorizationPrecision").setChecked(false);
        require(WindowState::authorization(window).empty() && !WindowState::model(window) &&
                quality(window,authorizationRequired),"request leaves active authorization and model unchanged");
        respond(dialog);
    });
}
void authorize(Window& window) {
    authorizationRequest(window,[&] { click(window,"authorizeReduction"); },
                         [](QDialog& dialog) { click(dialog,"confirmAuthorization"); });
}
void load(Window& window,const fs::path& file) {
    require(WindowState::load(window,file),"successful original load "+pathText(file));
    settle();
}
void lifecycle(const fs::path& samples,const fs::path& output) {
    const auto columns=samples/"Columns";
    require(!savedAutomatic(),"S01 absent preference defaults OFF");
    Window window(samples,output);
    settle();
    auto& button=widget<QPushButton>(window,"parametrise");
    require(!button.isHidden() && quality(window,"NOT CONVERTED"),"S02 OFF shows idle manual button");
    setAuto(window,true,false);
    require(!button.isHidden() && !savedAutomatic() && quality(window,"NOT CONVERTED"),"S07/08/09 Cancel keeps opening OFF and does not trigger conversion");
    setAuto(window,false);
    require(!savedAutomatic() && !button.isHidden(),"S04 explicit OFF persists");
    click(window,"parametrise");
    require(quality(window,"EXACT"),"S10 exact manual conversion");
    const auto* first=WindowState::model(window);
    require(first && first->translation.element->classification==smd_parametric::EngineeringClassification::Column,"manual qualified model");
    const auto preserved=geometryBytes(*first);
    setAuto(window,true);
    require(button.isHidden() && savedAutomatic(),"S03/05 accepted ON persists and hides manual action");
    require(WindowState::model(window)==first && geometryBytes(*first)==preserved,"S12 settings change preserves the current model");
    setAuto(window,false,false);
    require(savedAutomatic() && button.isHidden() && WindowState::model(window)==first,"S07/08 cancel restores opening ON");
    {
        Window reopened(samples,output);
        settle();
        require(quality(reopened,"EXACT") && widget<QPushButton>(reopened,"parametrise").isHidden(),
                "S05/11 separately constructed application window reads ON and converts successful startup load");
    }
    authorizationRequest(window,[&] { load(window,columns/s6); },
                         [](QDialog& dialog) { click(dialog,"declineAuthorization"); });
    require(quality(window,authorizationRequired) && !WindowState::model(window) && WindowState::document(window) &&
            WindowState::authorization(window).empty(),"S13/19 automatic attempt and decline preserve new original without authorization");
    require(window.windowTitle().contains(s6) && widget<QAction>(window,"exportAction").isEnabled() &&
            !widget<QComboBox>(window,"parametricMode").isEnabled(),"P21 failed automatic conversion preserves current original and export");
    authorizationRequest(window,[&] { click(window,"authorizeReduction"); },
                         [](QDialog& dialog) { dialog.close(); });
    require(quality(window,authorizationRequired) && WindowState::authorization(window).empty() &&
            !QApplication::activeModalWidget(),"cancelled request retains the state and does not reopen");
    click(window,"inspectReduction");
    require(widget<QComboBox>(window,"representation").currentIndex()==int(Representation::Reductions) &&
            widget<QComboBox>(window,"component").currentIndex()==1,"P22 inspect actual isolated R[0]");
    authorize(window);
    require(quality(window,"CONSERVATIVE") && WindowState::authorization(window)==std::vector<std::size_t>{0},
            "S17 confirmation retries once with current individual authorization");
    const auto doc=WindowState::document(window);
    const auto* qualified=WindowState::model(window);
    modal([&] { require(!WindowState::load(window,output/"missing.smd"),"malformed or missing load fails"); },
          [](QDialog& warning) { warning.accept(); });
    require(WindowState::document(window)==doc && WindowState::model(window)==qualified &&
            WindowState::authorization(window)==std::vector<std::size_t>{0},"S15 failed load retains original, qualified result, and authorization");
    click(window,"authorizeReduction");
    require(quality(window,authorizationRequired) && !WindowState::model(window) && WindowState::authorization(window).empty() &&
            !QApplication::activeModalWidget(),"S18 withdrawal restores authorization-required state without a repeated prompt");
    authorize(window);
    require(quality(window,"CONSERVATIVE"),"re-authorization still qualifies");
    authorizationRequest(window,[&] { load(window,columns/s6); },
                         [](QDialog& dialog) { click(dialog,"declineAuthorization"); });
    require(quality(window,authorizationRequired) && WindowState::authorization(window).empty(),
            "S14 same-file reload clears authorization and reassesses");
    load(window,columns/"COL_PLAIN_WIDE-HEAD.smd");
    require(quality(window,"FAILED") && WindowState::pending(window).empty() &&
            window.windowTitle().contains("WIDE-HEAD") && widget<QAction>(window,"exportAction").isEnabled(),
            "S16 fatal automatic conversion preserves the original, with no authorization request");
    setAuto(window,true,true,true);
    require(!savedAutomatic() && !button.isHidden() && quality(window,"FAILED"),"S06/09 accepted defaults restore OFF without running conversion");
    load(window,columns/s6);
    authorizationRequest(window,[&] { click(window,"parametrise"); },[&](QDialog& request) {
        modal([&] { click(request,"previewAuthorization"); },[&](QDialog& preview) {
            require(preview.objectName()=="authorizationPreview" &&
                    widget<QLabel>(preview,"authorizationPreviewTitle").text().contains("PREVIEW — NOT AUTHORIZED"),
                    "dedicated preview window identifies its actual authorization state");
            require(widget<QLabel>(preview,"authorizationPreviewError").text().contains("Preview unavailable") &&
                    WindowState::authorization(window).empty(),"offscreen rendering failure stays private to the preview");
            load(window,columns/plain);
        });
    });
    require(quality(window,"NOT CONVERTED") && WindowState::pending(window).empty() &&
            WindowState::authorization(window).empty() && !QApplication::activeModalWidget(),
            "successful specimen change closes both open dialogs and clears the preview and approval state");
    load(window,columns/s6);
    authorizationRequest(window,[&] { click(window,"parametrise"); },
                         [](QDialog& dialog) { click(dialog,"declineAuthorization"); });
    authorize(window);
    require(quality(window,"CONSERVATIVE") && WindowState::authorization(window)==std::vector<std::size_t>{0},
            "manual authorization runs complete qualification immediately");
    click(window,"authorizeReduction");
    require(quality(window,authorizationRequired) && !WindowState::model(window) && WindowState::authorization(window).empty(),
            "P23 manual withdrawal restores authorization required");
    const auto renamed=output/"unclassified.smd";
    fs::copy_file(columns/plain,renamed);
    load(window,renamed);
    require(quality(window,"NOT CONVERTED") && WindowState::authorization(window).empty(),"S13/14 successful OFF load clears all prior state");
    click(window,"parametrise");
    require(WindowState::model(window)->translation.element->classification==smd_parametric::EngineeringClassification::Unclassified,
            "classification uses actual loaded basename");
    std::cout<<"PASS — S01–S19 preference, conversion, scoped authorization and load transactions\n";
}
int pixelCount(const QImage& image,const std::function<bool(QColor)>& match) {
    int count=0;
    for(int y=0;y<image.height();++y)
        for(int x=0;x<image.width();++x)
            if(match(image.pixelColor(x,y))) ++count;
    return count;
}
bool blue(QColor color) { return color.blue()>200 && color.green()>130 && color.red()<115 && color.blue()>color.green()+40; }
bool amber(QColor color) { return color.red()>190 && color.green()>90 && color.green()<195 && color.blue()<90; }
bool yellow(QColor color) { return color.red()>210 && color.green()>200 && color.blue()<90; }

QImage capture(QWidget& window,Viewport& view,const fs::path& output,std::string_view name) {
    settle(110);
    view.redraw();
    const auto raster=output/(std::string(name)+"-viewport.png");
    require(view.capture(pathText(raster)),"actual OCCT frame "+std::string(name)+": "+view.error());
    const QImage image(QString::fromStdU16String(raster.u16string()));
    require(!image.isNull(),"read OCCT frame");
    auto frame=window.grab();
    QPainter overlay(&frame);
    overlay.drawImage(QRect(view.mapTo(&window,QPoint(0,0)),view.size()),image);
    overlay.end();
    require(frame.save(QString::fromStdU16String((output/(std::string(name)+".png")).u16string())),
            "save application widgets and OCCT frame");
    return image;
}
QImage capture(Window& window,const fs::path& output,std::string_view name) {
    return capture(window,WindowState::viewport(window),output,name);
}
void hover(Viewport& view,QPoint pixel) {
    const auto logical=(QPointF(pixel)/view.devicePixelRatioF()).toPoint();
    const auto global=view.mapToGlobal(logical);
    QMouseEvent move(QEvent::MouseMove,logical,logical,global,Qt::NoButton,Qt::NoButton,Qt::NoModifier);
    QApplication::sendEvent(&view,&move);
}
void desktop(const fs::path& samples,const fs::path& output) {
    const auto columns=samples/"Columns";
    Window window(samples,output);
    window.show();
    settle(140);
    auto& view=WindowState::viewport(window);
    require(view.ready() && view.error().empty(),"native xcb/OpenGL view: "+view.error());
    auto& tree=widget<QTreeWidget>(window,"parametricTree");
    auto& pick=widget<QComboBox>(window,"parametricPickTarget");
    auto& original=widget<QComboBox>(window,"representation");
    auto& isolate=widget<QComboBox>(window,"parametricIsolation");
    original.setCurrentIndex(int(Representation::Candidate));
    const auto native=capture(window,output,"C01-original");
    require(ViewState::original(view) && ViewState::graphics(view).empty(),"original principal foreground");
    const auto before=geometryBytes(*WindowState::document(window));
    click(window,"parametrise");
    require(quality(window,"EXACT") && !ViewState::original(view),"P13/19 exact parametric-only view");
    const auto* model=WindowState::model(window);
    const auto paramBefore=geometryBytes(*model);
    const auto& section=model->constituents.front().section;
    view.resetCamera();
    const auto principal=capture(window,output,"C02-principal");
    require(principal!=native && pixelCount(principal,blue)>100,"principal profile/vector visibly rasterized");
    visibility(window,"visibleBodies",false);
    const auto decorations=capture(window,output,"C03-profile-vector");
    require(decorations!=principal && ViewState::graphicCount(view,Graphic::Body)==0 && pixelCount(decorations,blue)>100,
            "P15 visible profile/vector with all filled prisms hidden");
    const auto mid=section.centre.Translated(gp_Vec(section.centre,section.tip)*0.54);
    auto pixel=view.project(mid);
    require(view.pick(pixel.x(),pixel.y()).empty(),"original identity never assigned to parametric arrow");
    require(WindowState::selected(window)==ConstituentId{Role::Principal} &&
            tree.currentItem()->text(0).startsWith("Bp"),"P17 arrow picks the Bp row");
    require(pixelCount(capture(window,output,"C03-selected"),yellow)>100,"selected constituent graphics use a visible highlight");
    hover(view,pixel);
    settle(680);
    require(QToolTip::isVisible() && QToolTip::text().contains("Bp") && QToolTip::text().contains("Vector:"),
            "P12 actual viewport hover presents parameter-derived tooltip");
    const auto constituentTooltip=QToolTip::text();
    visibility(window,"visibleVectors",false);
    settle(320);
    require(!QToolTip::isVisible() && ViewState::graphicCount(view,Graphic::Vector)==0,"hiding vectors dismisses visible tooltip");
    view.orient(V3d_Zneg);
    view.fit();
    pixel=view.project(section.centre);
    view.pick(pixel.x(),pixel.y());
    require(WindowState::selected(window)==ConstituentId{Role::Principal},"profile selects same constituent");
    hover(view,pixel);
    settle(680);
    require(QToolTip::isVisible() && QToolTip::text()==constituentTooltip,"profile has the same live tooltip as its vector");
    visibility(window,"visibleVectors",true);
    view.resetCamera();
    visibility(window,"visibleProfiles",false);
    visibility(window,"visibleVectors",false);
    const auto labelPixel=view.project(section.tip)+QPoint(qRound(10*view.devicePixelRatioF()),-qRound(10*view.devicePixelRatioF()));
    view.pick(labelPixel.x(),labelPixel.y());
    require(WindowState::selected(window)==ConstituentId{Role::Principal},"label selects the same constituent");
    visibility(window,"visibleLabels",false);
    require(ViewState::graphicCount(view,Graphic::Label)==0,"labels have independent visibility");
    view.pick(labelPixel.x(),labelPixel.y());
    require(!WindowState::selected(window),"hidden label, profile, body, and vector cannot be picked");
    visibility(window,"visibleProfiles",true);
    visibility(window,"visibleVectors",true);
    visibility(window,"visibleBodies",true);
    visibility(window,"visibleLabels",true);
    layer(window,Mode::Combined);
    view.resetCamera();
    const auto overlaid=capture(window,output,"C04-combined");
    require(ViewState::original(view) && pixelCount(overlaid,blue)>100,"coincident parametric overlay remains visible");
    require(original.currentIndex()==int(Representation::Candidate),"Combined preserves chosen original B");
    pick.setCurrentIndex(0);
    widget<QComboBox>(window,"pick").setCurrentIndex(int(Kind::Body));
    const auto bodyPoint=section.centre.Translated(gp_Vec(section.centre,section.tip)*0.52);
    pixel=view.project(bodyPoint);
    const auto originalId=view.pick(pixel.x(),pixel.y());
    require(!originalId.empty() && !WindowState::selected(window),"P18 Combined targets original derived body identity");
    pick.setCurrentIndex(1);
    require(ViewState::selectionTarget(view),"explicit parametric picking target activated");
    for(const auto* name:{"visibleProfiles","visibleVectors","visibleLabels"}) visibility(window,name,false);
    require(view.pick(pixel.x(),pixel.y()).empty() && WindowState::selected(window)==ConstituentId{Role::Principal},
            "P18 same Combined point targets distinct parametric body identity");
    hover(view,pixel);
    settle(680);
    require(QToolTip::isVisible() && QToolTip::text()==constituentTooltip,"body has the same live tooltip as its profile and vector");
    for(const auto* name:{"visibleProfiles","visibleVectors","visibleLabels"}) visibility(window,name,true);
    require(geometryBytes(*WindowState::document(window))==before && geometryBytes(*model)==paramBefore,
            "P26 source and qualified solids unchanged after OpenGL rendering and selection");

    load(window,columns/combined);
    click(window,"parametrise");
    require(quality(window,"EXACT"),"multiple constructive roles exact");
    view.resetCamera();
    capture(window,output,"C05-constituents");
    for(const auto& [control,role]:{std::pair{"visiblePrincipal",Role::Principal},
                                    std::pair{"visibleAdditions",Role::Addition},
                                    std::pair{"visibleReductions",Role::Reduction}}) {
        visibility(window,control,false);
        require(ViewState::graphics(view).size()==8 &&
                std::ranges::none_of(ViewState::graphics(view),[role](const auto& g) {return g.id && g.id->role==role;}),
                "P14 role switch hides only matching constituent graphics");
        visibility(window,control,true);
    }
    isolate.setCurrentIndex(isolate.findText("Ap,1"));
    auto* root=tree.topLevelItem(0);
    auto* addition=root->child(4)->child(0);
    tree.setCurrentItem(addition);
    require(ViewState::selected(view)==ConstituentId{Role::Addition,0} &&
            std::ranges::all_of(ViewState::graphics(view),[](const auto& g) {return g.id==ConstituentId{Role::Addition,0};}),
            "P16/17 tree highlights all and only the isolated feature's visible graphics");
    view.fit();
    capture(window,output,"C06-isolate");
    layer(window,Mode::Regenerated);
    view.fit();
    require(ViewState::graphicCount(view,Graphic::Regenerated)==1 && ViewState::graphics(view).size()==1,
            "Sp mode shows one complete physical solid");
    capture(window,output,"C07-regenerated");

    load(window,columns/s6);
    const auto s6Before=geometryBytes(*WindowState::document(window));
    QTemporaryDir previewExports;
    require(previewExports.isValid(),"private desktop export regression directory");
    const fs::path exportDirectory(previewExports.path().toStdU16String());
    exportDocument(*WindowState::document(window),exportDirectory/"before.json");
    authorizationRequest(window,[&] { click(window,"parametrise"); },[](QDialog& dialog) {
        click(dialog,"declineAuthorization");
    });
    require(quality(window,authorizationRequired) && ViewState::original(view),"P21 original renders after an exact-only attempt");
    capture(window,output,"R02-01-authorization-required");
    const auto originalCamera=view.camera();
    authorizationRequest(window,[&] { click(window,"authorizeReduction"); },[&](QDialog& request) {
        require(request.grab().save(QString::fromStdU16String((output/"R02-02-authorization-request.png").u16string())),
                "capture live request with quantitative evidence");
        modal([&] { click(request,"previewAuthorization"); },[&](QDialog& preview) {
            auto* previewView=dynamic_cast<Viewport*>(preview.findChild<QWidget*>("authorizationPreviewViewport"));
            require(previewView && previewView!=&view && previewView->ready() && previewView->error().empty(),
                    "separate native preview viewport is ready");
            require(widget<QLabel>(preview,"authorizationPreviewTitle").text().contains("PREVIEW — NOT AUTHORIZED") &&
                    ViewState::graphicCount(*previewView,Graphic::PreviewOriginal)==1 &&
                    ViewState::graphicCount(*previewView,Graphic::PreviewEnvelope)==1 &&
                    ViewState::graphicCount(*previewView,Graphic::Omission)==2 &&
                    !ViewState::selectionTarget(*previewView),"distinct, non-qualified preview presentation objects");
            previewView->orient(V3d_XnegYnegZpos);
            previewView->fit();
            const auto image=capture(preview,*previewView,output,"R02-03-unauthorized-preview");
            require(pixelCount(image,amber)>500 && pixelCount(image,[](QColor color) {
                return color.green()>200 && color.blue()>200 && color.red()<135;
            })>80,"distinct cyan original and amber omissions are actually drawn");
            widget<QCheckBox>(preview,"previewEnvelope").setChecked(false);
            require(ViewState::graphicCount(*previewView,Graphic::PreviewEnvelope)==0 &&
                    ViewState::graphicCount(*previewView,Graphic::Omission)==2,"preview layer visibility independent");
            click(preview,"closeAuthorizationPreview");
        });
        click(request,"declineAuthorization");
    });
    require(quality(window,authorizationRequired) && WindowState::authorization(window).empty() &&
            ViewState::graphics(view).empty() && geometryBytes(*WindowState::document(window))==s6Before &&
            view.camera()->Center().Distance(originalCamera->Center())<1e-7 &&
            view.camera()->Scale()==originalCamera->Scale(),"closing preview and declining leave ordinary inspection intact");
    exportDocument(*WindowState::document(window),exportDirectory/"after.json");
    require(fileBytes(exportDirectory/"before.json")==fileBytes(exportDirectory/"after.json"),
            "unauthorized preview preserves the original GEO-Export payload byte-for-byte");
    authorize(window);
    require(quality(window,"CONSERVATIVE"),"P20 desktop conservative state");
    model=WindowState::model(window);
    const auto qualifiedBefore=geometryBytes(*model);
    visibility(window,"visibleOmission",true);
    layer(window,Mode::Regenerated);
    view.orient(V3d_Yneg);
    view.fit();
    const auto omission=capture(window,output,"R02-04-authorized-conservative");
    require(ViewState::graphicCount(view,Graphic::Omission)==2 && pixelCount(omission,amber)>20,
            "P24 two qualified omission bodies produce amber framebuffer pixels");
    layer(window,Mode::Parametric);
    isolate.setCurrentIndex(isolate.findText("Rp,1"));
    view.orient(V3d_XnegYnegZpos);
    for(const auto* name:{"visibleBodies","visibleProfiles","visibleVectors","visibleLabels"}) visibility(window,name,false);
    view.fit();
    require(pixelCount(capture(window,output,"C08-omission-detail"),amber)>500,
            "individual qualified omission solids remain visible without the reduction envelope");
    for(const auto* name:{"visibleBodies","visibleProfiles","visibleVectors","visibleLabels"}) visibility(window,name,true);
    view.fit();
    tree.setCurrentItem(tree.topLevelItem(0)->child(5)->child(0));
    capture(window,output,"C09-parameters");
    require(geometryBytes(*WindowState::document(window))==s6Before && geometryBytes(*model)==qualifiedBefore,
            "P26 conservative original, qualified/omission rendering preserves geometry");
    modal([&] { widget<QAction>(window,"settingsAction").trigger(); },[&](QDialog& dialog) {
        require(!widget<QCheckBox>(dialog,"parametriseOnLoad").isChecked(),"factory OFF in actual settings dialog");
        require(dialog.grab().save(QString::fromStdU16String((output/"C10-settings.png").u16string())),"capture settings dialogue");
        dialog.reject();
    });
    click(window,"authorizeReduction");
    require(quality(window,authorizationRequired) && ViewState::graphics(view).empty() && ViewState::original(view),
            "P23 live conservative graphics removed upon withdrawal");
    require(view.error().empty(),"repeated rendering and document changes leave the viewport usable");
    std::cout<<"PASS — xcb/OpenGL rendering, profiles, full arrows, viewport/tree selection, hovering, isolation, informed authorization and omissions\n";
}
}
int main(int argc,char** argv) {
    QApplication app(argc,argv);
    try {
        require(argc==2 || argc==3,"usage: smd-inspector-parametric-ui-tests <samples> [desktop-capture-directory]");
        QTemporaryDir storage;
        require(storage.isValid(),"isolated QSettings and exports");
        QSettings::setPath(QSettings::IniFormat,QSettings::UserScope,storage.path());
        QSettings::setPath(QSettings::IniFormat,QSettings::SystemScope,storage.path());
        if(argc==2) lifecycle(argv[1],fs::path(storage.path().toStdU16String()));
        else {
            const fs::path output(argv[2]);
            fs::create_directories(output);
            desktop(argv[1],output);
        }
    } catch(const std::exception& e) { std::cerr<<e.what()<<'\n';return 1; }
}
