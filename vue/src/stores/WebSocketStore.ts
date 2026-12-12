import { defineStore } from 'pinia';
import { useWebSocket } from '@/stores/WebSocket';
import { KEY } from '@/generated/protocol';
import type { IModbusBank, ICamera, TKey } from '@/generated/protocol';
import { useAppStore } from './AppStore.ts';

import type { TMessage } from '@/types';
import type { IWebSocketStore, IPort, IDallas, IProgress, IMessage, IDiscovery, IInfo, IDevice, IBuffer, IEvent, IModbus, IModbusProfile, IModbusRaw, IModbusVarView, ISerialPort, ISettings } from '@/types';
import { decodeCells, mbRegisters } from '@/utils/modbusCodec';

const initialState = (): IWebSocketStore => ({
  main: {
    ports: {},
    info: {
      id: 0,
      firmware: [],
      totalBytes: 0,
      usedBytes: 0,
      uptime: 0,
      date: 0,
      name: '',
      board: 0,
      freeHeap: 0,
      minFreeHeap: 0,
      maxBlock: 0,
      stackFree: 0,
      fragmentation: 0,
      loopLastUs: 0,
      loopMaxUs: 0,
      loopP95Us: 0,
      loopCount: 0,
      clients: 0,
      scripts: 0,
      peers: 0,
      wifi: 0,
      diagnostics: 0,
      ethernet: 0,
      ethSpeed: 0,
      ethIp: [0, 0, 0, 0],
    },
    device: { command: 0, analog: 0, now: 0, list: 0, message: '' },
    camera: {
      command: 0,
      resolution: 1,
      quality: 12,
      brightness: 0,
      contrast: 0,
      saturation: 0,
      sharpness: 0,
      effect: 0,
      wbMode: 0,
      aec: 1,
      agc: 1,
      awb: 1,
      aec2: 0,
      denoise: 0,
      colorbar: 0,
      hmirror: 0,
      vflip: 0,
      rotation: 0,
      awbGain: 1,
      dcw: 0,
      bpc: 1,
      wpc: 1,
      rawGma: 1,
      lenc: 1,
      aeLevel: 0,
      agcGain: 0,
      aecValue: 0,
      ready: 0,
      psram: 0,
      flash: 0,
      pid: 0,
      ver: 0,
    },
    serialport: {
      command: 0,
      status: 0,
      enabled: 1,
      baud: 9600,
      dataBits: 8,
      parity: 0,
      stopBits: 1,
      flags: 0,
      rxCount: 0,
      txCount: 0,
      rxLen: 0,
      txLen: 0,
      rx: [],
      tx: [],
    },
    buffer: { empty: 0, head: 0, tail: 0, count: 0, data: [] },
    event: { command: 0, subCommand: 0, value1: 0, value2: 0, name: '' },
    modbus: {
      command: 0,
      role: 0,
      address: 1,
      baud: 9600,
      dataBits: 8,
      parity: 0,
      stopBits: 1,
      txPin: 27,
      rxPin: 14,
      dePin: -1,
      status: 0,
      lastFunction: 0,
      lastAddress: 0,
      lastError: 0,
      requests: 0,
      errors: 0,
      point: 0,
      ok: 0,
      pad: [0, 0],
      value: 0,
      text: '',
    },
    modbusProfile: {
      command: 0,
      version: 1,
      deviceCount: 0,
      pointCount: 0,
      reserved: [0, 0],
      devices: [],
      points: [],
    },
    modbusRaw: {
      command: 0,
      slave: 1,
      function: 3,
      address: 0,
      length: 1,
      autoCrc: 1,
      request: [],
      requestLen: 0,
      response: [],
      responseLen: 0,
      status: 0,
      reserved: 0,
      elapsed: 0,
    },
    vars: {},
    bank: {},
    dallas: {},
    discovery: {},
    slots: {},
  },
  settings: {
    wifiDhcp: 1,
    wifiMode: 1,
    authMode: 1,
    version: 1,
    device: 0,
    wifiIp: [],
    wifiSubnet: [],
    wifiGateway: [],
    wifiDns: [],
    wifiSsid: '',
    wifiPass: '',
    authLogin: '',
    authPass: '',
    ethEnabled: 0,
    ethDhcp: 1,
    ethIp: [],
    ethSubnet: [],
    ethGateway: [],
    ethDns: [],
    discovery: 0,
    discoveryInterval: 5,
    discoveryPort: 0,
  },
  progress: { status: 0, empty: 0, size: 0, length: 0 },
  message: { type: 0, active: 0, handler: 0, date: 0, index: 0, id: 0, len: 0, text: '' },
});

export const useWebSocketStore = defineStore('webSocketStore', {
  state: initialState,
  actions: {
    SET_SETTINGS(value: ISettings) {
      this.settings = value;
    },
    SET_PROGRESS(value: IProgress) {
      this.progress = value;
    },
    CLEAR_PROGRESS() {
      this.progress = { status: 0, empty: 0, size: 0, length: 0 };
    },
    SET_PORT(port: IPort) {
      const gpio = port.gpio.toString();
      this.main.ports[gpio] = port;
    },
    SET_DALLAS(data: IDallas) {
      const name = (data.address || []).map((i) => (i < 16 ? `0${i.toString(16)}` : i.toString(16))).join('');
      this.main.dallas[name] = data;
    },
    SET_DISCOVERY(data: IDiscovery) {
      const id = data.id.toString(16);
      this.main.discovery[id] = data;
    },
    SET_INFO(value: IInfo) {
      this.main.info = value;
    },
    SET_DEVICE(value: IDevice) {
      this.main.device = value;
    },
    SET_CAMERA(value: ICamera) {
      this.main.camera = value;
    },
    SET_SERIALPORT(value: ISerialPort) {
      this.main.serialport = value;
    },
    SET_MODBUS(value: IModbus) {
      this.main.modbus = value;
    },

    SET_MODBUSBANK(value: IModbusBank) {
      const bank = { ...this.main.bank };
      for (let i = 0; i < value.count && i < value.cells.length; i++) {
        bank[value.start + i] = value.cells[i];
      }
      this.main.bank = bank;
      this.applyBankRange(value.start, value.count, value.quality);
    },
    SET_MODBUSRAW(value: IModbusRaw) {
      this.main.modbusRaw = value;
    },
    SET_MODBUSPROFILE(value: IModbusProfile) {
      this.main.modbusProfile = value;
      this.rebuildVars();
    },

    applyBankRange(start: number, count: number, quality: number) {
      const profile = this.main.modbusProfile;
      const vars = { ...this.main.vars };
      const now = Math.floor(Date.now() / 1000);

      for (let i = 0; i < profile.pointCount; i++) {
        const point = profile.points[i];
        const width = mbRegisters(point.type, point.registers);
        if (start >= point.local + width || point.local >= start + count) continue;

        const cells: number[] = [];
        for (let r = 0; r < width; r++) cells.push(this.main.bank[point.local + r] ?? 0);
        const decoded = decodeCells(point, cells);
        vars[point.id] = {
          id: point.id,
          name: point.name,
          type: point.type,
          unit: point.unit,
          decimals: point.decimals,
          value: decoded.value,
          text: decoded.text,
          quality,
          updated: now,
        };
      }
      this.main.vars = vars;
    },

    rebuildVars() {
      const profile = this.main.modbusProfile;
      const vars: Record<string, IModbusVarView> = {};
      const now = Math.floor(Date.now() / 1000);

      for (let i = 0; i < profile.pointCount; i++) {
        const point = profile.points[i];
        const width = mbRegisters(point.type, point.registers);
        const cells: number[] = [];
        for (let r = 0; r < width; r++) cells.push(this.main.bank[point.local + r] ?? 0);
        const decoded = decodeCells(point, cells);
        vars[point.id] = {
          id: point.id,
          name: point.name,
          type: point.type,
          unit: point.unit,
          decimals: point.decimals,
          value: decoded.value,
          text: decoded.text,
          quality: 1,
          updated: now,
        };
      }
      this.main.vars = vars;
    },
    SET_BUFFER(value: IBuffer) {
      this.main.buffer = value;
    },
    SET_EVENT(value: IEvent) {
      this.main.event = value;
    },
    SET_MESSAGE(message: IMessage) {
      this.message = message;
      const { type } = message;
      if (type === 1) {
        const appStore = useAppStore();
        appStore.setNotification(message)
      }
      if (type === 2) {
        const index = message.index;
        this.main.slots[index || 0] = message;
      }
    },
    onMessage({ key, object }: TMessage) {
      switch (key) {
        case KEY.SETTINGS:
          this.SET_SETTINGS(object);
          return;
        case KEY.PROGRESS:
          this.SET_PROGRESS(object);
          return;
        case KEY.PORT:
          this.SET_PORT(object);
          return;
        case KEY.DALLAS:
          this.SET_DALLAS(object);
          return;
        case KEY.DISCOVERY:
          this.SET_DISCOVERY(object);
          return;
        case KEY.MESSAGE:
          this.SET_MESSAGE(object);
          return;
        case KEY.INFO:
          this.SET_INFO(object);
          return;
        case KEY.DEVICE:
          this.SET_DEVICE(object);
          return;
        case KEY.CAMERA:
          this.SET_CAMERA(object);
          return;
        case KEY.SERIALPORT:
          this.SET_SERIALPORT(object);
          return;
        case KEY.MODBUS:
          this.SET_MODBUS(object);
          return;
        case KEY.MODBUSPROFILE:
          this.SET_MODBUSPROFILE(object);
          return;
        case KEY.MODBUSRAW:
          this.SET_MODBUSRAW(object);
          return;
        case KEY.MODBUSBANK:
          this.SET_MODBUSBANK(object);
          return;
        case KEY.BUFFER:
          this.SET_BUFFER(object);
          return;
        case KEY.EVENT:
          this.SET_EVENT(object);
          return;
        default:
          return;
      }
    },
    onSend(key: TKey | number, object?: object) {
      const store = useWebSocket();
      store.onSend(key, object);
    },
  },
});
