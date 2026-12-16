import React from 'react';
import { createRoot } from 'react-dom/client';

import { SpectrumAnalyzer } from '../../src/SpectrumAnalyzer';

import './style.css';

const endpoint = new URLSearchParams(window.location.search).get('endpoint') ?? undefined;

createRoot(document.getElementById('root')!).render(
  <React.StrictMode>
    <main><SpectrumAnalyzer endpoint={endpoint} /></main>
  </React.StrictMode>,
);
