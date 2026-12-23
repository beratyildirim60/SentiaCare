from fastapi.exceptions import RequestValidationError
from fastapi import FastAPI, Form, Request, Response
from fastapi.templating import Jinja2Templates
from fastapi.responses import HTMLResponse
from fastapi.staticfiles import StaticFiles
from fastapi.responses import RedirectResponse
from fastapi import Body, FastAPI
data = {}

app = FastAPI()
app.mount("/static", StaticFiles(directory="templates/static"), name="static")
templates = Jinja2Templates(directory="templates")


@app.get("/", response_class= HTMLResponse)
def load(request:Request):
    return templates.TemplateResponse("index.html", {"request": request})


@app.post("/api/watch/profile")
def setProfile(request: Request, name: str = Form(), lastName: str = Form(), blood: str= Form(...), age: str= Form(...)):

    print(name)
    print(lastName)
    print(blood)
    print(age)
    global data 
    data = {
        "name": name,
        "lastName": lastName,
        "blood": blood,
        "age": age
    }
    global msg
    msg= ""

    return RedirectResponse(url="/telemetry", status_code=303)



@app.get("/api/watch/profile")
def send():
    if data != {}:
        return data
    return Response(status_code=204)

@app.post("/api/watch/dropped")
async def receive(request: Request):
    global msg
    msg = (await request.body()).decode("utf-8", errors="replace").strip()
    print(f"Düşme durumu: {msg}")
    return templates.TemplateResponse("telem.html", {"request": request, "msg":msg })

@app.get("/telemetry", response_class=HTMLResponse)
def telemetry_sayfasi(request: Request):
    return templates.TemplateResponse("telem.html",{"request": request, "msg": msg})