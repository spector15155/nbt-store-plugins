"""Text IDs shared by the RHMI layout, dispatcher and release previews."""
LANGUAGES = {'en-UK':'English (UK)', 'en-US':'English (US)', 'de':'Deutsch',
             'es-ES':'Espanol', 'es-US':'Espanol (US)', 'fr-FR':'Francais',
             'fr-CA':'Francais (CA)', 'it':'Italiano', 'pt':'Portugues',
             'ru':'Russian', 'pl':'Polski', 'hu':'Hungarian', 'tr':'Turkce'}
TABS = ['Sport', 'Temperatures', 'G-Force', 'Vehicle']
RU_TABS = ['Спорт', 'Температуры', 'Перегрузки', 'Автомобиль']
# Each row follows the six positions of vm::pages.
ROWS = [
    ('Speed','Скорость','km/h','км/ч'), ('Engine speed','Обороты','rpm','об/мин'),
    ('Accelerator','Педаль газа','%','%'), ('Throttle','Дроссель','%','%'),
    ('Engine load','Нагрузка','%','%'), ('Manifold','Впуск','kPa','кПа'),
    ('Engine oil','Масло ДВС','°C','°C'), ('Coolant','Антифриз','°C','°C'),
    ('Gearbox','Коробка','°C','°C'), ('Intake air','На впуске','°C','°C'),
    ('Outside','Снаружи','°C','°C'), ('','','',''),
    ('Longitudinal','Продольная','g','g'), ('Peak accel.','Пик разгона','g','g'),
    ('Peak braking','Пик замедл.','g','g'), ('Speed','Скорость','km/h','км/ч'),
    ('','','',''), ('','','',''),
    ('Fuel level','Топливо','%','%'), ('ECU voltage','Питание ЭБУ','V','В'),
    ('Fuel rate','Расход','L/h','л/ч'), ('Air pressure','Атм. давл.','kPa','кПа'),
    ('Air flow','Воздух','g/s','г/с'), ('Speed','Скорость','km/h','км/ч')
]


def strings(ru):
    tabs = RU_TABS if ru else TABS
    result = {6:'\u00a0', 1:'Параметры автомобиля' if ru else 'Vehicle Data', 70:'Торможение' if ru else 'Braking',
              76:'Найдено несколько шлюзов' if ru else 'Multiple vehicle gateways found',
              77:'Блок не поддерживает запрошенные данные' if ru else 'Requested data rejected by the control unit',
              78:'Нет ответа от блока управления' if ru else 'No response from the control unit',
              71:'Разгон' if ru else 'Acceleration',
              79:'Сеть автомобиля недоступна' if ru else 'Vehicle network unavailable',
              80:'Шлюз не ответил на запрос адреса' if ru else 'No gateway identification reply',
              81:'Не удалось открыть UDP 7811' if ru else 'Cannot open UDP 7811',
              82:'Не удалось открыть сокет на HU' if ru else 'Cannot open HU socket',
              83:'Шлюз найден, TCP 6801 недоступен' if ru else 'Gateway identified, TCP 6801 unavailable',
              84:'Нет ответа UDP и TCP 6801' if ru else 'No UDP reply or TCP 6801 connection',
              85:'Связь со шлюзом прервана' if ru else 'Gateway connection closed',
              86:'Ошибка отправки запроса данных' if ru else 'Vehicle data request failed',
              87:'Данные через MOST. Доступны не все параметры' if ru else 'Using MOST. Some readings may be unavailable',
              88:'Ожидание данных через MOST' if ru else 'Waiting for MOST data',
              89:'Диагностика занята, повторяем подключение' if ru else 'Diagnostics busy, retrying',
              90:'Часть данных недоступна' if ru else 'Some readings are unavailable',
              73:'Нет связи со шлюзом' if ru else 'Gateway unavailable',
              74:'Ожидание данных автомобиля' if ru else 'Waiting for vehicle data',
              75:'Продольная перегрузка рассчитана по скорости' if ru else 'Longitudinal G estimated from speed'}
    result.update(enumerate(tabs,2))
    for i, row in enumerate(ROWS):
        if row[0]:
            result[10+i] = row[int(ru)]
            result[40+i] = row[2+int(ru)]
    return result


def resources():
    return {lang+'.txt': ('100000='+name+'\n'+''.join(
        f'{key}={value}\n' for key,value in sorted(strings(lang=='ru').items()))).encode('utf-8')
        for lang,name in LANGUAGES.items()}
